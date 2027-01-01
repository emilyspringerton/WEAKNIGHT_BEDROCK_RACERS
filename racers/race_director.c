#include "race_director.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rules/rules.h"

#define CAR_RADIUS 3.4f          /* units: a 4 m x 1.8 m hatch, as a circle for car-to-car contact */
#define DEG (3.14159265358979323846f / 180.0f)
#define EACH(it) for (Racer *it = d->r + 1; it <= d->r + RACE_MAX_CARS; it++)
#define SAY(...) do { if (!d->quiet) printf(__VA_ARGS__); } while (0)

const char *race_mode_name(int m) {
    static const char *const names[] = { "CIRCUIT", "ELIMINATION", "TIME TRIAL", "PRACTICE" };
    return (m >= 0 && m < 4) ? names[m] : "RACE";
}
static int id_of(const RaceDirector *d, const Racer *r) { return (int)(r - d->r); }

static void set_phase(RaceDirector *d, int phase, uint32_t now) {
    static const char *const names[] = { "lobby", "grid", "countdown", "racing", "results" };
    d->phase = phase;
    d->phase_start_ms = now;
    SAY("[RACE] %s (%s, %s)\n", names[phase], race_track_name(d->track.id), race_mode_name(d->mode));
}
static int load_track(RaceDirector *d, int track) {
    return race_track_load(&d->track, track) && race_scene_load(&d->world, d->track.scene);
}

/* ---- seats ---- */
static float grid_back(int k) { return 18.0f + 13.0f * (float)(k / 2) + ((k & 1) ? 6.5f : 0.0f); }   /* race_track_grid_slot's own */

static void seat(RaceDirector *d, Racer *r, int k) {
    float x, z, yaw;
    if (!r->seated) { memset(&r->car, 0, sizeof r->car); r->car.manual = race_car_manual_default(); }
    r->seated = 1;
    r->grid_slot = k;
    race_track_grid_slot(&d->track, k, &x, &z, &yaw);
    rally_car_place(&r->car, &d->world, x, z, yaw);
}
static void form_grid(RaceDirector *d) {
    int k = 0;
    EACH(r) {
        if (!r->present) continue;
        if (k >= race_max_racers()) { r->status = RACE_CAR_WAITING; continue; }
        seat(d, r, k);
        r->status = RACE_CAR_RACING;
        r->dist = -grid_back(k);
        r->seg = d->track.n - 1;
        r->laps_done = r->out_order = r->points = 0;
        r->lap_start_ms = r->last_lap_ms = r->best_lap_ms = r->finish_ms = 0;
        r->off_since = r->stuck_since = r->recover_flash_until = 0;
        r->position = ++k;
    }
    d->finished_count = d->out_count = d->leader_laps = 0;
    d->first_finish_ms = d->race_start_ms = 0;
    d->laps_target = race_laps(d->mode, d->track.laps, k);
}
static void adopt(RaceDirector *d, Racer *r, uint32_t now) {
    if (d->phase != RACE_PHASE_LOBBY && d->mode != RACE_MODE_PRACTICE) {
        if (r->status != RACE_CAR_WAITING) SAY("[RACE] player %d joined mid-race: waiting for the next one\n", id_of(d, r));
        r->status = RACE_CAR_WAITING;
        return;
    }
    int used[RACE_MAX_CARS] = { 0 }, k = 0;
    EACH(o) if (o->seated && o->grid_slot < RACE_MAX_CARS) used[o->grid_slot] = 1;
    while (k < RACE_MAX_CARS && used[k]) k++;
    if (k >= RACE_MAX_CARS || k >= race_max_racers()) { r->status = RACE_CAR_WAITING; return; }
    seat(d, r, k);
    r->status = RACE_CAR_RACING;
    r->dist = -grid_back(k);
    r->seg = d->track.n - 1;
    r->lap_start_ms = d->phase == RACE_PHASE_RACING ? now : 0;
    SAY("[RACE] player %d on grid slot %d\n", id_of(d, r), k + 1);
    if (!d->lobby_open_ms) d->lobby_open_ms = now;
}

int race_director_init(RaceDirector *d, int mode, int track, uint32_t now) {
    int quiet = d->quiet;
    race_scene_free(&d->world);
    memset(d, 0, sizeof *d);
    d->quiet = quiet;
    d->mode = (mode < 0 || mode >= race_mode_count()) ? RACE_MODE_CIRCUIT : mode;
    if (!load_track(d, (track < 0 || track >= race_track_count()) ? 0 : track)) return 0;
    set_phase(d, RACE_PHASE_LOBBY, now);
    return 1;
}
void race_director_free(RaceDirector *d) { race_scene_free(&d->world); }
void race_director_join(RaceDirector *d, int player) { memset(&d->r[player], 0, sizeof d->r[player]); d->r[player].present = 1; }
void race_director_leave(RaceDirector *d, int player) {
    SAY("[RACE] player %d left\n", player);
    memset(&d->r[player], 0, sizeof d->r[player]);
}

/* ---- a car's tick ---- */
static void drive(RaceDirector *d, Racer *r) {
    RallyInput in;
    const SpCmd *c = &r->cmd;
    RallyCar *b = &r->car;
    in.throttle = c->fwd > 0.0f ? c->fwd : 0.0f;
    in.brake = c->fwd < 0.0f ? -c->fwd : 0.0f;
    in.steer = c->str;
    in.handbrake = (c->buttons & RACE_BTN_HANDBRAKE) != 0;
    in.shift_up = (c->buttons & RACE_BTN_GEAR_UP) != 0;
    in.shift_down = (c->buttons & RACE_BTN_GEAR_DOWN) != 0;
    in.clutch = (float)((c->buttons & RACE_BTN_CLUTCH_MASK) >> RACE_BTN_CLUTCH_SHIFT) / 15.0f;
    if (in.shift_up || in.shift_down) b->manual = 1;                                  /* touch the box and it is yours */
    if (in.clutch > 0.05f) b->clutch_manual = b->manual = 1;                          /* and the clutch: now it can stall */
    rally_car_tick(b, &in, race_track_surface_at(&d->track, b->body.x, b->body.z), &d->world);
}
static void hold_on_grid(RaceDirector *d, Racer *r) {
    RallyCar *b = &r->car;
    race_track_grid_slot(&d->track, r->grid_slot, &b->body.x, &b->body.z, &b->body.yaw);
    b->body.vx = b->body.vz = 0.0f;
    b->gear = b->clutch_manual ? (b->gear == 0 ? RALLY_GEAR_N : b->gear) : (b->gear < 1 ? 1 : b->gear);
}

/* back on the line where it was, pointing the right way, not on top of another car */
static void recover(RaceDirector *d, Racer *r, uint32_t now) {
    float s = fmodf(r->dist, d->track.total), x, z, yaw;
    if (s < 0.0f) s += d->track.total;
    race_track_point_at(&d->track, s - 6.0f, &x, &z, &yaw);
    EACH(o) {
        if (o == r || !o->seated) continue;
        float dx = o->car.body.x - x, dz = o->car.body.z - z;
        if (dx * dx + dz * dz < (CAR_RADIUS * 3.0f) * (CAR_RADIUS * 3.0f)) {
            x += cosf(-yaw * DEG) * CAR_RADIUS * 3.0f;
            z += sinf(-yaw * DEG) * CAR_RADIUS * 3.0f;
            break;
        }
    }
    rally_car_place(&r->car, &d->world, x, z, yaw);
    r->off_since = r->stuck_since = 0;
    r->recover_flash_until = now + 1500;
    r->reset_cooldown_until = now + 2000;
}

static void track_car(RaceDirector *d, Racer *r, uint32_t now) {
    const RaceTrack *t = &d->track;
    const SpBody *b = &r->car.body;
    int seg; float frac;
    float off = race_track_locate(t, b->x, b->z, r->seg, 2, &seg, &frac);
    float s_old = fmodf(r->dist, t->total);
    if (s_old < 0.0f) s_old += t->total;
    float ds = race_track_s(t, seg, frac) - s_old;
    if (ds < -t->total * 0.5f) ds += t->total;
    if (ds > t->total * 0.5f) ds -= t->total;
    if (off <= t->offtrack) { r->dist += ds; r->seg = seg; }      /* only progress made on or near the track counts */

    /* lost, stuck, on its roof, fallen out of the world, or asked */
    if (off > t->offtrack) { if (!r->off_since) r->off_since = now; }
    else r->off_since = 0;
    if (fabsf(r->cmd.fwd) > 0.3f && rally_car_kmh(&r->car) < 3.0f) { if (!r->stuck_since) r->stuck_since = now; }
    else r->stuck_since = 0;
    int reset = (r->cmd.buttons & RACE_BTN_RESET) != 0, reset_edge = reset && !r->reset_prev;
    r->reset_prev = reset;
    if ((r->off_since && now - r->off_since > (uint32_t)race_recover_ms()) ||
        (r->stuck_since && now - r->stuck_since > (uint32_t)race_stuck_ms()) ||
        fabsf(b->roll) > 70.0f || fabsf(b->pitch) > 70.0f || b->y < -200.0f ||
        (reset_edge && now >= r->reset_cooldown_until))
        recover(d, r, now);

    int laps = r->dist >= 0.0f ? (int)(r->dist / t->total) : -1;
    if (laps <= r->laps_done || laps < 1) return;
    uint32_t lap_ms = now - r->lap_start_ms;
    r->last_lap_ms = lap_ms;
    if (!r->best_lap_ms || lap_ms < r->best_lap_ms) r->best_lap_ms = lap_ms;
    r->lap_start_ms = now;
    r->laps_done = laps;
    SAY("[RACE] player %d lap %d in %.3f s%s\n", id_of(d, r), laps, lap_ms / 1000.0f, r->best_lap_ms == lap_ms ? " (best)" : "");
    if (d->laps_target > 0 && laps >= d->laps_target && d->mode == RACE_MODE_CIRCUIT) {
        r->status = RACE_CAR_FINISHED;
        r->finish_ms = now - d->race_start_ms;
        d->finished_count++;
        if (!d->first_finish_ms) d->first_finish_ms = now;
    }
}

/* cars bump: push apart and trade the closing speed */
static void collide(RaceDirector *d) {
    EACH(a) {
        if (!a->seated || a->status == RACE_CAR_OUT) continue;
        for (Racer *c = a + 1; c <= &d->r[RACE_MAX_CARS]; c++) {
            if (!c->seated || c->status == RACE_CAR_OUT) continue;
            SpBody *A = &a->car.body, *C = &c->car.body;
            float dx = C->x - A->x, dz = C->z - A->z, d2 = dx * dx + dz * dz, min = CAR_RADIUS * 2.0f;
            if (d2 >= min * min || d2 < 1e-6f) continue;
            float len = sqrtf(d2), nx = dx / len, nz = dz / len, push = (min - len) * 0.5f;
            A->x -= nx * push; A->z -= nz * push;
            C->x += nx * push; C->z += nz * push;
            float rel = (C->vx - A->vx) * nx + (C->vz - A->vz) * nz;
            if (rel < 0.0f) {
                float imp = -rel * 0.65f;                          /* restitution 0.3, equal masses */
                A->vx -= nx * imp; A->vz -= nz * imp;
                C->vx += nx * imp; C->vz += nz * imp;
            }
        }
    }
}

/* finished by time, then on the road by distance, then the eliminated (last out = best); the timed modes by best lap */
static int ahead(const RaceDirector *d, const Racer *y, const Racer *x) {
    if (d->mode == RACE_MODE_TIME_TRIAL || d->mode == RACE_MODE_PRACTICE)
        return y->best_lap_ms && (!x->best_lap_ms || y->best_lap_ms < x->best_lap_ms);
    int xr = x->status == RACE_CAR_FINISHED ? 0 : (x->status == RACE_CAR_OUT || x->status == RACE_CAR_DNF ? 2 : 1);
    int yr = y->status == RACE_CAR_FINISHED ? 0 : (y->status == RACE_CAR_OUT || y->status == RACE_CAR_DNF ? 2 : 1);
    if (xr != yr) return yr < xr;
    if (xr == 0) return y->finish_ms < x->finish_ms;
    if (xr == 2) return y->out_order > x->out_order;
    return y->dist > x->dist;
}
static void order(RaceDirector *d) {
    Racer *o[RACE_MAX_CARS];
    int n = 0;
    EACH(r) if (r->seated && r->status != RACE_CAR_WAITING) o[n++] = r;
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++)
        if (ahead(d, o[b], o[a])) { Racer *t = o[a]; o[a] = o[b]; o[b] = t; }
    for (int k = 0; k < n; k++) o[k]->position = k + 1;
}
static int running(const RaceDirector *d) {
    int n = 0;
    for (int i = 1; i <= RACE_MAX_CARS; i++) n += d->r[i].seated && d->r[i].status == RACE_CAR_RACING;
    return n;
}

static void eliminate(RaceDirector *d, uint32_t now) {
    int leader = 0;
    EACH(r) if (r->seated && r->status == RACE_CAR_RACING && r->laps_done > leader) leader = r->laps_done;
    while (leader > d->leader_laps) {
        d->leader_laps++;
        if (!race_elim_cut(d->mode, d->leader_laps, running(d))) continue;
        Racer *last = NULL;
        EACH(r) if (r->seated && r->status == RACE_CAR_RACING && (!last || r->dist < last->dist)) last = r;
        if (!last) continue;
        last->status = RACE_CAR_OUT;
        last->out_order = ++d->out_count;
        SAY("[RACE] player %d ELIMINATED after lap %d\n", id_of(d, last), d->leader_laps);
    }
    if (running(d) != 1 || d->out_count == 0) return;
    EACH(r) if (r->seated && r->status == RACE_CAR_RACING) {       /* the last car running wins */
        r->status = RACE_CAR_FINISHED;
        r->finish_ms = now - d->race_start_ms;
        d->finished_count++;
        if (!d->first_finish_ms) d->first_finish_ms = now;
    }
}
static void finish(RaceDirector *d, uint32_t now) {
    EACH(r) if (r->seated && r->status == RACE_CAR_RACING) {
        /* the other modes end with everyone still running: that is a classification, not a DNF */
        if (d->mode == RACE_MODE_CIRCUIT) r->status = RACE_CAR_DNF;
        else { r->status = RACE_CAR_FINISHED; r->finish_ms = now - d->race_start_ms; }
    }
    order(d);
    EACH(r) if (r->seated) {
        r->points = r->status == RACE_CAR_DNF ? 0 : race_points(r->position);
        r->total_points += r->points;
        SAY("[RACE] P%d player %d%s best %.3f points %d\n", r->position, id_of(d, r), r->status == RACE_CAR_DNF ? " DNF" : "",
            r->best_lap_ms / 1000.0f, r->points);
    }
    d->races_run++;
    set_phase(d, RACE_PHASE_RESULTS, now);
}
static void lights_out(RaceDirector *d, uint32_t now) {
    d->race_start_ms = now;
    EACH(r) if (r->seated) r->lap_start_ms = now;
    set_phase(d, RACE_PHASE_RACING, now);
}

void race_director_tick(RaceDirector *d, uint32_t now) {
    uint32_t in_phase = now - d->phase_start_ms;
    int racers = 0;
    EACH(r) if (r->present) { if (!r->seated) adopt(d, r, now); racers++; }
    EACH(r) if (r->seated) drive(d, r);
    if (d->phase <= RACE_PHASE_COUNTDOWN) EACH(r) if (r->seated) hold_on_grid(d, r);
    switch (d->phase) {
    case RACE_PHASE_LOBBY:
        if (!racers) d->lobby_open_ms = 0;
        else if (!d->lobby_open_ms) d->lobby_open_ms = now;
        if (d->mode == RACE_MODE_PRACTICE && racers) { form_grid(d); lights_out(d, now); }
        else if (race_lobby_go(d->mode, racers, d->lobby_open_ms ? (int)(now - d->lobby_open_ms) : 0)) {
            form_grid(d);
            set_phase(d, RACE_PHASE_GRID, now);
        }
        break;
    case RACE_PHASE_GRID:
        if ((int)in_phase >= race_grid_ms()) set_phase(d, RACE_PHASE_COUNTDOWN, now);
        break;
    case RACE_PHASE_COUNTDOWN:
        if ((int)in_phase >= race_countdown_ms()) lights_out(d, now);
        break;
    case RACE_PHASE_RACING:
        EACH(r) {
            if (!r->seated) continue;
            if (r->status == RACE_CAR_RACING) track_car(d, r, now);
            else { r->car.body.vx *= 0.97f; r->car.body.vz *= 0.97f; }               /* done: coast to a stop */
        }
        if (race_cars_collide(d->mode)) collide(d);
        order(d);
        if (d->mode == RACE_MODE_ELIMINATION) eliminate(d, now);
        if (race_should_end(d->mode, (int)(now - d->race_start_ms), running(d), d->finished_count,
                            d->first_finish_ms ? (int)(now - d->first_finish_ms) : 0))
            finish(d, now);
        break;
    case RACE_PHASE_RESULTS:
        EACH(r) if (r->seated) { r->car.body.vx *= 0.95f; r->car.body.vz *= 0.95f; }
        if ((int)in_phase < race_results_ms()) break;
        if (!load_track(d, race_next_track(d->track.id, race_track_count())) && !load_track(d, 0)) break;
        EACH(r) {
            Racer keep = *r;
            memset(r, 0, sizeof *r);
            r->present = keep.present; r->cmd = keep.cmd; r->total_points = keep.total_points;
        }
        d->lobby_open_ms = 0;
        set_phase(d, RACE_PHASE_LOBBY, now);
        break;
    }
}

static uint32_t positive(int v) { return v > 0 ? (uint32_t)v : 0u; }
void race_director_pack(const RaceDirector *d, RaceState *s, uint32_t now) {
    int in_phase = (int)(now - d->phase_start_ms), left = 0;
    memset(s, 0, sizeof *s);
    s->phase = (uint8_t)d->phase;
    s->mode = (uint8_t)d->mode;
    s->track = (uint8_t)d->track.id;
    s->laps = (uint8_t)(d->laps_target > 255 ? 255 : d->laps_target);
    s->next_track = (uint8_t)race_next_track(d->track.id, race_track_count());
    switch (d->phase) {
    case RACE_PHASE_LOBBY: if (d->lobby_open_ms) left = race_lobby_ms(d->mode) - (int)(now - d->lobby_open_ms); break;
    case RACE_PHASE_GRID: left = race_grid_ms() - in_phase; s->light = 4; break;
    case RACE_PHASE_COUNTDOWN: left = race_countdown_ms() - in_phase; s->light = (uint8_t)race_countdown_light(left); break;
    case RACE_PHASE_RESULTS: left = race_results_ms() - in_phase; s->race_ms = d->phase_start_ms - d->race_start_ms; break;
    case RACE_PHASE_RACING:
        s->race_ms = now - d->race_start_ms;
        if (race_session_ms(d->mode) > 0) left = race_session_ms(d->mode) - (int)s->race_ms;
        else if (d->first_finish_ms) left = race_dnf_grace_ms() - (int)(now - d->first_finish_ms);
        break;
    }
    s->phase_left_ms = positive(left);
    for (int i = 1; i <= RACE_MAX_CARS; i++) {
        const Racer *r = &d->r[i];
        const RallyCar *b = &r->car;
        if (!r->present) continue;
        RaceCarState *c = &s->cars[s->car_count++];
        c->player = (uint8_t)i;
        c->seated = (uint8_t)r->seated;
        c->status = (uint8_t)r->status;
        c->position = (uint8_t)r->position;
        c->lap = (uint8_t)(r->laps_done < 0 ? 0 : (r->laps_done > 255 ? 255 : r->laps_done));
        c->points = (uint16_t)r->total_points;
        c->dist = r->dist;
        c->last_lap_ms = r->last_lap_ms; c->best_lap_ms = r->best_lap_ms; c->finish_ms = r->finish_ms;
        if (!r->seated) continue;
        c->gear = (uint8_t)(b->gear == RALLY_GEAR_N ? RACE_NEUTRAL : b->gear);
        c->rpm = (uint16_t)(b->rpm < 0.0f ? 0.0f : b->rpm);
        c->kmh_x10 = (uint16_t)(rally_car_kmh(b) * 10.0f);
        c->slip = (uint8_t)(b->slip * 255.0f);
        c->surface = (uint8_t)b->surface;
        c->throttle = (uint8_t)(b->throttle * 255.0f);
        c->steer = (int8_t)(b->steer * 127.0f);
        c->flags = (uint8_t)((b->braking ? RACE_CARF_BRAKING : 0) | (b->wheelspin ? RACE_CARF_WHEELSPIN : 0) |
                             (b->manual ? RACE_CARF_MANUAL : 0) | (now < r->recover_flash_until ? RACE_CARF_RECOVER : 0) |
                             (b->clutch_manual ? RACE_CARF_CLUTCH : 0) | (b->stalled ? RACE_CARF_STALLED : 0) |
                             (b->stalled && b->crank_ticks > 0 ? RACE_CARF_CRANKING : 0) |
                             (d->phase <= RACE_PHASE_COUNTDOWN ? RACE_CARF_HELD : 0));
        c->x = b->body.x; c->y = b->body.y; c->z = b->body.z;
        c->yaw = b->body.yaw; c->pitch = b->body.pitch; c->roll = b->body.roll;
        c->vx = b->body.vx; c->vz = b->body.vz;
    }
}
