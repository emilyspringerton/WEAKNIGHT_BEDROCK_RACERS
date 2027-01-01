#include "wf_sim.h"
#include <stdio.h>
#include <string.h>
#include "rules/rules.h"

#define EACH_MAN(id) for (int id = 1; id <= WF_PLAYERS; id++) if (s->man[id].present)
#define SAY(...) do { if (!s->quiet) printf(__VA_ARGS__); } while (0)
#define RADIUS 0.4f
#define STEP 0.65f

static float rnd(WfSim *s) {                     /* 0..1 */
    s->rng ^= s->rng << 13; s->rng ^= s->rng >> 17; s->rng ^= s->rng << 5;
    return (float)(s->rng & 0xffffffu) / 16777216.0f;
}
static float dist3(const float a[3], const float b[3]) {
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}
static float dist2(const float a[3], float x, float z) { return sqrtf((a[0] - x) * (a[0] - x) + (a[2] - z) * (a[2] - z)); }

WfEvent *wf_event(WfSim *s, int type) {
    WfEvent *e = &s->ev[s->ev_seq % WF_EVENTS];
    memset(e, 0, sizeof *e);
    e->type = type; e->seq = s->ev_seq++; e->tick = s->tick;
    return e;
}

/* ---- hurting and dying ---- */
static void leave_vehicle(WfSim *s, int id, int thrown) {
    WfSoldier *m = &s->man[id];
    if (m->ride < 0) return;
    WfVehicle *v = &s->car[m->ride];
    const float *half = wf_vehicle_half(v->kind);
    v->crew[m->seat] = 0;
    v->empty_ms = s->now;
    m->ride = -1;
    if (thrown) return;
    for (int try = 0; try < 4; try++) {          /* left, right, behind, in front: wherever there is room */
        float d[3], off = try < 2 ? half[0] + 0.9f : half[2] + 0.9f;
        wf_dir(v->yaw + (try == 0 ? 90.0f : (try == 1 ? -90.0f : (try == 2 ? 180.0f : 0.0f))), 0.0f, d);
        float x = v->pos[0] + d[0] * off, z = v->pos[2] + d[2] * off, px = x, pz = z;
        if (wf_push(&px, &pz, v->pos[1] - 0.5f, STEP, WF_TALL, RADIUS) && try < 3) continue;
        m->pos[0] = px; m->pos[2] = pz;
        break;
    }
    float ground = wf_stand(m->pos[0], m->pos[2], v->pos[1], STEP), feet = v->pos[1] - wf_vehicle_base(v->kind);
    m->pos[1] = feet > ground ? feet : ground;
    for (int k = 0; k < 3; k++) m->vel[k] = v->vel[k] * (v->landed ? 0.3f : 0.7f);
    m->grounded = m->chute = 0;
}
static void die(WfSim *s, int id, int by, int weapon) {
    WfSoldier *m = &s->man[id];
    if (!m->alive) return;
    leave_vehicle(s, id, 1);
    m->alive = 0;
    m->deaths++;
    m->respawn_ms = s->now + (uint32_t)wf_respawn_ms();
    s->tickets[m->team] -= wf_death_cost();
    if (by == id || by < 1 || !s->man[by].present || s->man[by].team == m->team) by = 0;
    if (by) { s->man[by].kills++; s->man[by].score += wf_score_kill(); }
    WfEvent *e = wf_event(s, WF_EV_KILL);
    e->a = by; e->b = id; e->w = weapon;
}
void wf_hurt_soldier(WfSim *s, int id, float amount, int by, int weapon, const float *from) {
    WfSoldier *m = &s->man[id];
    if (!m->alive || amount <= 0.0f || s->now < m->shield_ms) return;
    m->hp -= amount;
    m->hurt_ms = s->now;
    if (by > 0 && by != id) { m->last_by = by; m->last_with = weapon; }
    WfEvent *e = wf_event(s, WF_EV_HURT);
    e->to = id; e->w = weapon;
    for (int k = 0; k < 3; k++) e->p[k] = from ? from[k] : m->pos[k];
    if (by > 0 && by != id) { e = wf_event(s, WF_EV_HIT); e->to = by; e->a = m->hp <= 0.0f; e->b = 4; }
    if (m->hp <= 0.0f) die(s, id, by > 0 ? by : m->last_by, weapon);
}
static void blast(WfSim *s, const float p[3], int weapon, int by, int team, int direct, float nose);
void wf_wreck(WfSim *s, int i, int by, int weapon) {
    WfVehicle *v = &s->car[i];
    if (!v->live) return;
    v->live = 0;
    v->respawn_ms = s->now + (uint32_t)wf_vehicle_respawn_ms(v->kind);
    int crewed = v->crew[0] || v->crew[1];
    for (int k = 0; k < 2; k++) if (v->crew[k]) { int id = v->crew[k]; s->man[id].last_by = by; die(s, id, by, weapon); }
    v->crew[0] = v->crew[1] = 0;
    if (by > 0 && s->man[by].present && crewed && s->man[by].team != v->team) s->man[by].score += wf_score_wreck(v->kind);
    WfEvent *e = wf_event(s, WF_EV_BOOM);
    e->w = WF_CRASH; e->a = v->kind;
    memcpy(e->p, v->pos, sizeof e->p);
}
void wf_hurt_vehicle(WfSim *s, int i, float amount, int by, int weapon) {
    WfVehicle *v = &s->car[i];
    if (!v->live || amount <= 0.0f) return;
    v->hp -= amount;
    if (by > 0) { v->last_by = by; v->last_with = weapon; }
    if (by > 0 && amount >= 1.0f) { WfEvent *e = wf_event(s, WF_EV_HIT); e->to = by; e->a = v->hp <= 0.0f; e->b = v->kind; }
    for (int k = 0; k < 2; k++) if (v->crew[k] && amount >= 1.0f) {
        WfEvent *e = wf_event(s, WF_EV_HURT);
        e->to = v->crew[k]; e->w = weapon;
        memcpy(e->p, by > 0 ? (s->man[by].ride >= 0 ? s->car[s->man[by].ride].pos : s->man[by].pos) : v->pos, sizeof e->p);
    }
    if (v->hp <= 0.0f) wf_wreck(s, i, by > 0 ? by : v->last_by, weapon);
}
/* the angle a hit comes in at, off the nose: 0 head on, 180 from behind */
static float off_nose(const WfVehicle *v, const float dir[3]) {
    float d[3], flat = sqrtf(dir[0] * dir[0] + dir[2] * dir[2]);
    if (flat < 0.05f) return 90.0f;
    wf_dir(v->yaw, 0.0f, d);
    float c = -(dir[0] * d[0] + dir[2] * d[2]) / flat;
    return acosf(c > 1.0f ? 1.0f : (c < -1.0f ? -1.0f : c)) * 57.29578f;
}
static void blast(WfSim *s, const float p[3], int w, int by, int team, int direct, float nose) {
    float reach = (float)wf_weapon_blast_cm(w) * 0.01f;
    WfEvent *e = wf_event(s, WF_EV_BOOM);
    e->w = w; e->a = by;
    memcpy(e->p, p, sizeof e->p);
    if (direct >= 0) wf_hurt_vehicle(s, direct, (float)wf_weapon_vs_vehicle(w, s->car[direct].kind) * (float)wf_armour_permille(s->car[direct].kind, (int)nose) * 0.001f, by, w);
    for (int i = 0; i < WF_PADS; i++) {
        WfVehicle *v = &s->car[i];
        if (!v->live || i == direct || ((v->crew[0] || v->crew[1]) && v->team == team)) continue;
        float d = dist3(p, v->pos) - wf_vehicle_half(v->kind)[0];
        wf_hurt_vehicle(s, i, (float)wf_weapon_vs_vehicle(w, v->kind) * (float)wf_blast_permille((int)(fmaxf(d, 0.0f) * 100.0f), wf_weapon_blast_cm(w)) * 0.001f, by, w);
    }
    EACH_MAN(id) {
        WfSoldier *m = &s->man[id];
        if (!m->alive || m->ride >= 0 || (m->team == team && id != by)) continue;
        float chest[3] = { m->pos[0], m->pos[1] + 1.0f, m->pos[2] }, d = dist3(p, chest);
        if (d > reach) continue;
        const float up[3] = { p[0], p[1] + 0.3f, p[2] };
        if (d > 1.2f && !wf_clear(up, chest)) continue;                       /* a wall is a wall */
        wf_hurt_soldier(s, id, (float)wf_weapon_damage(w) * (float)wf_blast_permille((int)(d * 100.0f), wf_weapon_blast_cm(w)) * 0.001f, by, w, p);
    }
}

/* ---- rays against people and machines ---- */
static float ray_man(const WfSoldier *m, const float p[3], const float d[3], float len, int *head) {
    /* the nearest pass of the ray to the upright line through him */
    float ox = p[0] - m->pos[0], oz = p[2] - m->pos[2], a = d[0] * d[0] + d[2] * d[2], b = ox * d[0] + oz * d[2];
    float t = a > 1e-6f ? -b / a : 0.0f;
    if (t < 0.0f || t > len) return len;
    float x = ox + d[0] * t, z = oz + d[2] * t, y = p[1] + d[1] * t - m->pos[1];
    if (x * x + z * z > 0.37f * 0.37f || y < 0.0f || y > WF_TALL + 0.05f) return len;
    if (head) *head = y > 1.5f;
    return fmaxf(t - 0.3f, 0.0f);
}
static float ray_vehicle(const WfVehicle *v, const float p[3], const float d[3], float len) {
    const float *h = wf_vehicle_half(v->kind);
    float y = v->yaw * 0.01745329f, c = cosf(y), n = sinf(y), t0 = 0.0f, t1 = len;
    float rx = p[0] - v->pos[0], rz = p[2] - v->pos[2];
    const float o[3] = { rx * c - rz * n, p[1] - v->pos[1], rx * n + rz * c }, e[3] = { d[0] * c - d[2] * n, d[1], d[0] * n + d[2] * c };
    for (int i = 0; i < 3; i++) {
        if (fabsf(e[i]) < 1e-6f) { if (fabsf(o[i]) > h[i]) return len; continue; }
        float a = (-h[i] - o[i]) / e[i], b = (h[i] - o[i]) / e[i];
        if (a > b) { float q = a; a = b; b = q; }
        if (a > t0) t0 = a;
        if (b < t1) t1 = b;
        if (t0 > t1) return len;
    }
    return t0;
}
/* what the ray meets first that the shooter's side would want to hit: a man's id, a vehicle as -1 - slot, or 0 */
static int ray_all(const WfSim *s, const float p[3], const float d[3], float *len, int team, int own, int *head) {
    int got = 0, h = 0;
    *len = wf_ray(p, d, *len);
    for (int i = 0; i < WF_PADS; i++) {
        const WfVehicle *v = &s->car[i];
        if (!v->live || i == own || ((v->crew[0] || v->crew[1]) && v->team == team)) continue;
        float t = ray_vehicle(v, p, d, *len);
        if (t < *len) { *len = t; got = -1 - i; }
    }
    EACH_MAN(id) {
        const WfSoldier *m = &s->man[id];
        if (!m->alive || m->ride >= 0 || m->team == team) continue;
        float t = ray_man(m, p, d, *len, &h);
        if (t < *len) { *len = t; got = id; if (head) *head = h; }
    }
    return got;
}

/* ---- firing ---- */
static int trigger(WfSim *s, WfGun *g, int w, int held, int edge) {
    if (g->reload_ms) {
        if (s->now < g->reload_ms) return 0;
        g->reload_ms = 0;
        g->mag = wf_weapon_mag(w);
    }
    if (g->mag <= 0 || s->now < g->ready_ms || !(wf_weapon_auto(w) ? held : edge)) return 0;
    g->ready_ms = s->now + (uint32_t)wf_weapon_interval_ms(w);
    g->mag--;
    return 1;
}
static void reload(WfSim *s, WfGun *g, int w, int carried) {
    if (g->reload_ms || g->mag >= wf_weapon_mag(w) || (carried && g->mags <= 0)) return;
    if (carried) g->mags--;
    g->reload_ms = s->now + (uint32_t)wf_weapon_reload_ms(w);
}
static void shoot(WfSim *s, int id, int w, const float p[3], float yaw, float pitch, int sights, int moving, int own) {
    WfSoldier *m = &s->man[id];
    float spread = (float)wf_weapon_spread_mrad(w) * (float)wf_spread_permille(w, sights, moving) * 0.001f * 0.0573f;
    float a = rnd(s) * 6.2832f, r = sqrtf(rnd(s)) * spread, d[3];
    wf_dir(yaw + cosf(a) * r / fmaxf(cosf(pitch * 0.01745f), 0.2f), pitch + sinf(a) * r, d);
    m->fired_ms = s->now;
    m->shield_ms = 0;
    if (own >= 0) s->car[own].fired_ms[m->seat] = s->now;
    if (wf_weapon_blast(w)) {
        WfShot *q = NULL;
        for (int i = 0; i < WF_SHOTS && !q; i++) if (!s->shot[i].live) q = &s->shot[i];
        if (!q) return;
        q->live = 1; q->weapon = w; q->owner = id; q->team = m->team; q->from = own; q->born_ms = s->now;
        float speed = (float)wf_weapon_speed_cms(w) * 0.01f, carry = w == WF_BOMB || w == WF_POD ? 1.0f : (w == WF_GRENADE ? 0.6f : 0.0f);
        for (int k = 0; k < 3; k++) { q->pos[k] = p[k]; q->vel[k] = d[k] * speed + carry * (own >= 0 ? s->car[own].vel[k] : m->vel[k]); }
        WfEvent *e = wf_event(s, WF_EV_LAUNCH);
        e->a = id; e->w = w;
        memcpy(e->p, q->pos, sizeof e->p); memcpy(e->q, q->vel, sizeof e->q);
        return;
    }
    float len = (float)wf_weapon_range(w);
    int head = 0, hit = ray_all(s, p, d, &len, m->team, own, &head);
    WfEvent *e = wf_event(s, WF_EV_SHOT);
    e->a = id; e->w = w; e->b = hit != 0;
    for (int k = 0; k < 3; k++) { e->p[k] = p[k]; e->q[k] = p[k] + d[k] * len; }
    float punch = (float)wf_falloff_permille(w, (int)len) * 0.001f;
    if (hit > 0) wf_hurt_soldier(s, hit, (float)wf_weapon_damage(w) * punch * (head ? (float)wf_head_permille() * 0.001f : 1.0f), id, w, p);
    if (hit < 0) wf_hurt_vehicle(s, -1 - hit, (float)wf_weapon_vs_vehicle(w, s->car[-1 - hit].kind) * punch, id, w);
}
static void wrench(WfSim *s, int id, const float p[3], const float d[3]) {
    WfSoldier *m = &s->man[id];
    for (int i = 0; i < WF_PADS; i++) {
        WfVehicle *v = &s->car[i];
        float reach = (float)wf_weapon_range(WF_WRENCH), full = (float)wf_vehicle_hp(v->kind);
        if (!v->live || (v->team != m->team && (v->crew[0] || v->crew[1])) || v->hp >= full || ray_vehicle(v, p, d, reach) >= reach) continue;
        float by = (float)wf_wrench_per_s() * (float)wf_weapon_interval_ms(WF_WRENCH) * 0.001f;
        v->hp = fminf(full, v->hp + by);
        m->fired_ms = s->now;
        for (m->mended += by; m->mended >= (float)wf_score_repair_per(); m->mended -= (float)wf_score_repair_per()) m->score++;
        return;
    }
}

static void tick_shots(WfSim *s) {
    for (int i = 0; i < WF_SHOTS; i++) {
        WfShot *q = &s->shot[i];
        if (!q->live) continue;
        uint32_t age = s->now - q->born_ms;
        q->vel[1] -= 9.8f * (float)wf_weapon_drop_permille(q->weapon) * 0.001f * WF_DT;
        float speed = sqrtf(q->vel[0] * q->vel[0] + q->vel[1] * q->vel[1] + q->vel[2] * q->vel[2]), len = speed * WF_DT;
        if (speed < 0.01f) len = 0.0f;
        float d[3] = { 0, -1, 0 }, went = len;
        if (len > 0.0f) for (int k = 0; k < 3; k++) d[k] = q->vel[k] / speed;
        int grenade = q->weapon == WF_GRENADE, hit = ray_all(s, q->pos, d, &went, q->team, q->from, NULL), stopped = went < len - 1e-5f || hit;
        for (int k = 0; k < 3; k++) q->pos[k] += d[k] * fmaxf(went - (stopped ? 0.05f : 0.0f), 0.0f);
        if (grenade) {                           /* it bounces off the world and waits for its fuse; off people too */
            if (stopped && !hit) {
                float n = wf_ground(q->pos[0], q->pos[2]);
                if (q->pos[1] < n + 0.35f) { q->vel[1] = fabsf(q->vel[1]) * 0.3f; q->vel[0] *= 0.55f; q->vel[2] *= 0.55f; q->pos[1] = n + 0.08f; }
                else { q->vel[0] *= -0.35f; q->vel[2] *= -0.35f; }
            }
            if (age < 2600 && !hit) continue;
        } else if (!stopped && age < 9000) continue;
        q->live = 0;
        blast(s, q->pos, q->weapon, q->owner, q->team, hit < 0 ? -1 - hit : -1, hit < 0 ? off_nose(&s->car[-1 - hit], d) : 0.0f);
    }
}

/* ---- coming and going ---- */
static void count(const WfSim *s, int n[2]) { n[0] = n[1] = 0; EACH_MAN(id) n[s->man[id].team]++; }

static void spawn(WfSim *s, int id) {
    WfSoldier *m = &s->man[id];
    uint32_t b = m->cmd.buttons;
    int at = (int)((b >> WF_SPAWN_SHIFT) & 7u);
    float cx = (float)wf_base_x(m->team) * 0.97f, cz = m->team ? 20.0f : -20.0f, r0 = 3.0f, r1 = 26.0f;
    if (at < wf_flag_count() && s->flag[at].owner == m->team) { cx = (float)wf_flag_x(at); cz = (float)wf_flag_z(at); r0 = 10.0f; r1 = 34.0f; }
    for (int tries = 0; tries < 12; tries++) {
        float a = rnd(s) * 6.2832f, r = r0 + rnd(s) * (r1 - r0), x = cx + cosf(a) * r, z = cz + sinf(a) * r;
        m->pos[0] = x; m->pos[2] = z;
        if (!wf_push(&x, &z, wf_ground(x, z), STEP, WF_TALL, 1.0f)) break;
        m->pos[0] = x; m->pos[2] = z;
    }
    m->pos[1] = wf_ground(m->pos[0], m->pos[2]);
    m->vel[0] = m->vel[1] = m->vel[2] = 0.0f;
    m->kit = (int)((b >> WF_KIT_SHIFT) & 3u);
    m->alive = m->grounded = 1;
    m->chute = m->slot = 0;
    m->ride = -1;
    m->hp = (float)wf_soldier_hp();
    m->last_by = 0;
    m->shield_ms = s->now + (uint32_t)wf_spawn_shield_ms();
    m->outside_ms = 0;
    for (int k = 0; k < 2; k++) {
        int w = wf_kit_weapon(m->kit, k);
        WfGun g = { wf_weapon_mag(w), wf_weapon_mags(w), 0, 0 };
        m->gun[k] = g;
    }
}
void wf_sim_join(WfSim *s, int id) {
    WfSoldier *m = &s->man[id];
    int n[2];
    count(s, n);
    memset(m, 0, sizeof *m);
    m->present = 1;
    m->team = wf_team_for(n[0], n[1], s->tickets[0], s->tickets[1]);
    m->ride = -1;
    m->respawn_ms = s->now + 1000;
    memset(s->owed[id], 0, sizeof s->owed[id]);
}
void wf_sim_leave(WfSim *s, int id) {
    leave_vehicle(s, id, 1);
    memset(&s->man[id], 0, sizeof s->man[id]);
}
static void new_round(WfSim *s) {
    s->phase = WF_PHASE_BATTLE;
    s->phase_ms = s->bleed_ms = s->now;
    s->tickets[0] = s->tickets[1] = wf_start_tickets();
    for (int f = 0; f < WF_FLAGS; f++) { s->flag[f].owner = -1; s->flag[f].way = 0.0f; }
    memset(s->car, 0, sizeof s->car);
    memset(s->shot, 0, sizeof s->shot);
    EACH_MAN(id) {
        WfSoldier *m = &s->man[id];
        m->alive = m->kills = m->deaths = m->score = 0;
        m->ride = -1;
        m->respawn_ms = s->now + 2000;
    }
    for (int i = 0; i < 24; i++) wf_vehicle_spawn(s, i);
}
void wf_sim_init(WfSim *s, uint32_t seed, uint32_t now) {
    int quiet = s->quiet;
    memset(s, 0, sizeof *s);
    s->quiet = quiet;
    s->map = wf_map();
    s->rng = seed ? seed : 1u;
    s->now = now;
    new_round(s);
}

/* ---- one soldier's tick ---- */
static void get_in(WfSim *s, int id) {
    WfSoldier *m = &s->man[id];
    int best = -1, seat = 0;
    float near = 1e9f;
    for (int i = 0; i < WF_PADS; i++) {
        const WfVehicle *v = &s->car[i];
        if (!v->live || ((v->crew[0] || v->crew[1]) && v->team != m->team)) continue;
        float d = dist3(m->pos, v->pos) - wf_vehicle_half(v->kind)[2];
        int free_seat = !v->crew[0] ? 0 : (wf_vehicle_seats(v->kind) > 1 && !v->crew[1] ? 1 : -1);
        if (free_seat >= 0 && d < 2.6f && d < near) { near = d; best = i; seat = free_seat; }
    }
    if (best < 0) return;
    WfVehicle *v = &s->car[best];
    if (!v->crew[0] && !v->crew[1]) { v->team = m->team; v->last_by = 0; if (v->kind == WF_TANK) v->aim_pitch = 0.0f; }
    v->crew[seat] = id;
    v->moved = 1;
    m->ride = best;
    m->seat = seat;
    m->sights = m->chute = 0;
}
static void walk(WfSim *s, WfSoldier *m) {
    float f[3], r[3], fwd = m->cmd.fwd, str = m->cmd.str, n = sqrtf(fwd * fwd + str * str);
    if (n > 1.0f) { fwd /= n; str /= n; }
    wf_dir(m->yaw, 0.0f, f);
    wf_dir(m->yaw - 90.0f, 0.0f, r);
    int sprint = (m->cmd.buttons & WF_SPRINT) && fwd > 0.5f && !m->sights && s->now - m->fired_ms > 250;
    float top = (float)(sprint ? wf_sprint_cms() : wf_walk_cms()) * 0.01f * (m->sights ? 0.55f : 1.0f) * (fwd < -0.1f ? 0.75f : 1.0f);
    if (m->pos[1] < WF_WATER_Y - 0.4f) top *= (float)wf_wade_permille() * 0.001f;
    float wx = (f[0] * fwd + r[0] * str) * top, wz = (f[2] * fwd + r[2] * str) * top, grip = (m->grounded ? 45.0f : (m->chute ? 12.0f : 6.0f)) * WF_DT;
    m->vel[0] = wf_toward(m->vel[0], wx, grip);
    m->vel[2] = wf_toward(m->vel[2], wz, grip);
    m->moving = n > 0.3f;
    if (m->grounded && (m->cmd.buttons & WF_JUMP) && !(m->prev & WF_JUMP)) { m->vel[1] = (float)wf_jump_cms() * 0.01f; m->grounded = 0; }
    if (!m->grounded) {
        m->vel[1] -= 12.0f * WF_DT;
        if (m->vel[1] < -9.0f && m->pos[1] - wf_ground(m->pos[0], m->pos[2]) > 9.0f) m->chute = 1;
        if (m->chute && m->vel[1] < -6.0f) m->vel[1] = wf_toward(m->vel[1], -6.0f, 40.0f * WF_DT);
    }
    m->pos[0] += m->vel[0] * WF_DT; m->pos[2] += m->vel[2] * WF_DT;
    wf_push(&m->pos[0], &m->pos[2], m->pos[1], STEP, WF_TALL, RADIUS);
    float edge = (float)wf_field_half() + 15.0f;
    m->pos[0] = fmaxf(-edge, fminf(edge, m->pos[0])); m->pos[2] = fmaxf(-edge, fminf(edge, m->pos[2]));
    m->pos[1] += m->vel[1] * WF_DT;
    float ground = wf_stand(m->pos[0], m->pos[2], m->pos[1], STEP);
    if (m->pos[1] <= ground || (m->grounded && m->pos[1] < ground + 0.45f)) {
        if (!m->grounded && !m->chute && m->vel[1] < -13.0f) wf_hurt_soldier(s, (int)(m - s->man), (-m->vel[1] - 13.0f) * 14.0f, 0, WF_CRASH, NULL);
        m->pos[1] = ground; m->vel[1] = 0.0f; m->grounded = 1; m->chute = 0;
    } else m->grounded = 0;
}
static void supply(WfSim *s, WfSoldier *m) {
    if (s->now < m->supply_ms) return;
    m->supply_ms = s->now + (uint32_t)wf_resupply_ms();
    int ours = dist2(m->pos, (float)wf_base_x(m->team), (float)wf_base_z(m->team)) < 150.0f;
    for (int f = 0; f < WF_FLAGS && !ours; f++) ours = s->flag[f].owner == m->team && dist2(m->pos, (float)wf_flag_x(f), (float)wf_flag_z(f)) < (float)wf_resupply_radius();
    for (int k = 0; k < 2 && ours; k++) if (m->gun[k].mags < wf_weapon_mags(wf_kit_weapon(m->kit, k))) m->gun[k].mags++;
}
static void tick_man(WfSim *s, int id) {
    WfSoldier *m = &s->man[id];
    uint32_t b = m->cmd.buttons, edge = b & ~m->prev;
    if (!m->alive) {
        if (s->phase == WF_PHASE_BATTLE && s->now >= m->respawn_ms && (b & WF_USE)) spawn(s, id);
        m->prev = b;
        return;
    }
    m->yaw = m->cmd.aim_x * 180.0f;
    m->pitch = fmaxf(-89.0f, fminf(89.0f, m->cmd.aim_y * 90.0f));
    if (edge & WF_USE) { if (m->ride >= 0) leave_vehicle(s, id, 0); else get_in(s, id); }
    if (m->hp < (float)wf_soldier_hp() && s->now - m->hurt_ms > (uint32_t)wf_regen_wait_ms()) m->hp = fminf((float)wf_soldier_hp(), m->hp + (float)wf_regen_per_s() * WF_DT);
    if (m->ride >= 0) {
        WfVehicle *v = &s->car[m->ride];
        if ((edge & WF_SEAT) && wf_vehicle_seats(v->kind) > 1 && !v->crew[1 - m->seat]) { v->crew[m->seat] = 0; m->seat = 1 - m->seat; v->crew[m->seat] = id; }
        memcpy(m->pos, v->pos, sizeof m->pos); memcpy(m->vel, v->vel, sizeof m->vel);
        for (int alt = 0; alt < 2; alt++) {
            int w = wf_vehicle_weapon(v->kind, m->seat, alt);
            if (w < 0) continue;
            WfGun *g = &v->gun[m->seat][alt];
            uint32_t bit = alt ? WF_ALT : WF_FIRE;
            if (trigger(s, g, w, (b & bit) != 0, (edge & bit) != 0)) {
                float p[3], yaw = m->yaw, pitch = m->pitch;
                wf_vehicle_muzzle(v, m->seat, alt, p, &yaw, &pitch);
                shoot(s, id, w, p, yaw, pitch, 1, 0, m->ride);
            }
            if (g->mag <= 0 || ((edge & WF_RELOAD) && g->mag < wf_weapon_mag(w))) reload(s, g, w, 0);
        }
        m->prev = b;
        return;
    }
    m->sights = (b & WF_ALT) != 0;
    int slot = (b & WF_SLOT2) ? 1 : 0;
    if (slot != m->slot) { m->slot = slot; m->gun[slot].ready_ms = s->now + 350; }
    walk(s, m);
    if (!m->alive) { m->prev = b; return; }
    int w = wf_kit_weapon(m->kit, slot);
    WfGun *g = &m->gun[slot];
    float eye[3] = { m->pos[0], m->pos[1] + WF_EYE, m->pos[2] };
    if (w == WF_WRENCH) {
        g->mag = wf_weapon_mag(w);
        float d[3];
        wf_dir(m->yaw, m->pitch, d);
        if (trigger(s, g, w, (b & WF_FIRE) != 0, 0)) wrench(s, id, eye, d);
    } else if (trigger(s, g, w, (b & WF_FIRE) != 0, (edge & WF_FIRE) != 0)) shoot(s, id, w, eye, m->yaw, m->pitch, m->sights, m->moving || !m->grounded, -1);
    if (w != WF_WRENCH && (g->mag <= 0 || (edge & WF_RELOAD))) reload(s, g, w, 1);
    supply(s, m);
    m->prev = b;
}

/* ---- the field ---- */
static void elbow_room(WfSim *s) {               /* men do not stand in the same place either */
    EACH_MAN(i) {
        WfSoldier *a = &s->man[i];
        if (!a->alive || a->ride >= 0) continue;
        for (int j = i + 1; j <= WF_PLAYERS; j++) {
            WfSoldier *b = &s->man[j];
            if (!b->present || !b->alive || b->ride >= 0) continue;
            float dx = b->pos[0] - a->pos[0], dz = b->pos[2] - a->pos[2], d2 = dx * dx + dz * dz;
            if (d2 > 0.64f || fabsf(a->pos[1] - b->pos[1]) > 1.6f) continue;
            if (d2 < 1e-4f) { dx = (i + j) & 1 ? 0.1f : -0.1f; dz = 0.05f; d2 = dx * dx + dz * dz; }
            float d = sqrtf(d2), k = (0.8f - d) * 0.12f / d;
            a->pos[0] -= dx * k; a->pos[2] -= dz * k;
            b->pos[0] += dx * k; b->pos[2] += dz * k;
        }
    }
}
static void outside(WfSim *s, const float p[3], uint32_t *since, int id, int car) {
    float half = (float)wf_field_half() + (car >= 0 && s->car[car].kind >= WF_PLANE ? 260.0f : 0.0f);
    if (fabsf(p[0]) < half && fabsf(p[2]) < half) { *since = 0; return; }
    if (!*since) *since = s->now;
    if (s->now - *since < (uint32_t)wf_outside_ms()) return;
    if (car >= 0) wf_hurt_vehicle(s, car, (float)wf_outside_per_s() * 3.0f * WF_DT, 0, WF_OUTSIDE);
    else wf_hurt_soldier(s, id, (float)wf_outside_per_s() * WF_DT, 0, WF_OUTSIDE, NULL);
}
static void tick_vehicles(WfSim *s) {
    for (int i = 0; i < WF_PADS; i++) {
        WfVehicle *v = &s->car[i];
        if (!v->live) {
            int ready = v->respawn_ms && s->now >= v->respawn_ms;
            if (i >= 24) {                       /* a flag's own: once somebody has held it a while */
                if (s->flag[i - 24].owner < 0) { v->respawn_ms = s->now + 8000; continue; }
                if (!v->respawn_ms) v->respawn_ms = s->now + 8000;
            }
            if (ready) wf_vehicle_spawn(s, i);
            continue;
        }
        wf_vehicle_tick(s, i);
        if (!v->live) continue;
        float full = (float)wf_vehicle_hp(v->kind);
        if (v->hp < full * (float)wf_vehicle_burn_permille() * 0.001f) wf_hurt_vehicle(s, i, (float)wf_vehicle_burn_per_s(v->kind) * WF_DT, 0, v->last_with);
        if (!v->live) continue;
        outside(s, v->pos, &v->outside_ms, 0, i);
        if (!v->live) continue;
        int manned = v->crew[0] || v->crew[1];
        if (manned) v->empty_ms = s->now;
        else if (v->moved && s->now - v->empty_ms > (uint32_t)wf_vehicle_abandon_ms()) { v->live = 0; v->respawn_ms = s->now + 1000; continue; }
        /* under the wheels */
        float speed = sqrtf(v->vel[0] * v->vel[0] + v->vel[2] * v->vel[2]);
        if (speed * 100.0f > (float)wf_roadkill_cms() && v->crew[0]) EACH_MAN(id) {
            WfSoldier *m = &s->man[id];
            if (m->alive && m->ride < 0 && m->team != v->team && fabsf(m->pos[1] - v->pos[1]) < 2.5f && dist2(m->pos, v->pos[0], v->pos[2]) < wf_vehicle_half(v->kind)[0] + 0.9f)
                wf_hurt_soldier(s, id, (float)wf_roadkill_damage((int)(speed * 100.0f)), v->crew[0], WF_CRASH, v->pos);
        }
    }
    /* two hulls do not share a place */
    for (int i = 0; i < WF_PADS; i++) for (int j = i + 1; j < WF_PADS; j++) {
        WfVehicle *a = &s->car[i], *b = &s->car[j];
        if (!a->live || !b->live) continue;
        float dx = b->pos[0] - a->pos[0], dz = b->pos[2] - a->pos[2], min = (wf_vehicle_half(a->kind)[0] + wf_vehicle_half(a->kind)[2] + wf_vehicle_half(b->kind)[0] + wf_vehicle_half(b->kind)[2]) * 0.5f;
        float d2 = dx * dx + dz * dz;
        if (d2 >= min * min || d2 < 1e-4f || fabsf(a->pos[1] - b->pos[1]) > 2.6f) continue;
        float d = sqrtf(d2), nx = dx / d, nz = dz / d, heavy = a->kind == WF_TANK && b->kind != WF_TANK ? 0.15f : (b->kind == WF_TANK && a->kind != WF_TANK ? 0.85f : 0.5f);
        float rel = (b->vel[0] - a->vel[0]) * nx + (b->vel[2] - a->vel[2]) * nz;
        a->pos[0] -= nx * (min - d) * heavy; a->pos[2] -= nz * (min - d) * heavy;
        b->pos[0] += nx * (min - d) * (1.0f - heavy); b->pos[2] += nz * (min - d) * (1.0f - heavy);
        if (rel >= 0.0f) continue;
        a->vel[0] += nx * rel * heavy * 1.2f; a->vel[2] += nz * rel * heavy * 1.2f;
        b->vel[0] -= nx * rel * (1.0f - heavy) * 1.2f; b->vel[2] -= nz * rel * (1.0f - heavy) * 1.2f;
        if (-rel > 9.0f) { wf_hurt_vehicle(s, i, rel * rel * 0.8f * heavy * 2.0f, b->team != a->team ? b->crew[0] : 0, WF_CRASH); wf_hurt_vehicle(s, j, rel * rel * 0.8f * (1.0f - heavy) * 2.0f, a->team != b->team ? a->crew[0] : 0, WF_CRASH); }
    }
}
static void tick_flags(WfSim *s) {
    int held[2] = { 0, 0 };
    for (int f = 0; f < WF_FLAGS; f++) {
        WfFlag *g = &s->flag[f];
        float x = (float)wf_flag_x(f), z = (float)wf_flag_z(f), r = (float)wf_flag_radius();
        g->men[0] = g->men[1] = 0;
        EACH_MAN(id) {
            const WfSoldier *m = &s->man[id];
            if (m->alive && (m->ride < 0 || s->car[m->ride].kind <= WF_TANK) && dist2(m->pos, x, z) < r && fabsf(m->pos[1] - wf_ground(x, z)) < 14.0f) g->men[m->team]++;
        }
        int side = g->men[1] > g->men[0], was = g->owner;
        float step = (float)wf_capture_permille_per_s(g->men[side], g->men[1 - side]) * WF_DT;
        g->way = wf_toward(g->way, side ? 1000.0f : -1000.0f, step);
        if (step == 0.0f && g->men[0] + g->men[1] == 0) g->way = wf_toward(g->way, g->owner < 0 ? 0.0f : (g->owner ? 1000.0f : -1000.0f), 40.0f * WF_DT);
        if (g->owner == 0 && g->way >= 0.0f) g->owner = -1;
        if (g->owner == 1 && g->way <= 0.0f) g->owner = -1;
        if (g->way <= -1000.0f) g->owner = 0;
        if (g->way >= 1000.0f) g->owner = 1;
        if (g->owner != was) {
            WfEvent *e = wf_event(s, WF_EV_FLAG);
            e->a = f; e->b = g->owner;
            if (g->owner >= 0) {
                EACH_MAN(id) if (s->man[id].alive && s->man[id].team == g->owner && dist2(s->man[id].pos, x, z) < r) s->man[id].score += wf_score_capture();
                SAY("[WF] flag %c to the %s, tickets %d - %d\n", 'A' + f, g->owner ? "east" : "west", s->tickets[0], s->tickets[1]);
            }
        }
        if (g->owner >= 0) held[g->owner]++;
    }
    int up = held[1] > held[0], every = wf_bleed_ms(held[up], held[1 - up]);
    if (!every) s->bleed_ms = s->now;
    else if (s->now - s->bleed_ms >= (uint32_t)every) { s->bleed_ms = s->now; s->tickets[1 - up]--; }
}
void wf_sim_tick(WfSim *s, uint32_t now) {
    s->now = now;
    s->tick++;
    EACH_MAN(id) tick_man(s, id);
    elbow_room(s);
    tick_vehicles(s);
    EACH_MAN(id) {
        WfSoldier *m = &s->man[id];
        if (!m->alive) continue;
        if (m->ride >= 0) { memcpy(m->pos, s->car[m->ride].pos, sizeof m->pos); continue; }
        outside(s, m->pos, &m->outside_ms, id, -1);
    }
    tick_shots(s);
    if (s->phase == WF_PHASE_RESULTS) {
        if (now - s->phase_ms >= (uint32_t)wf_results_ms()) { s->rounds++; new_round(s); }
        return;
    }
    tick_flags(s);
    for (int t = 0; t < 2; t++) if (s->tickets[t] <= 0) {
        s->tickets[t] = 0;
        s->phase = WF_PHASE_RESULTS;
        s->phase_ms = now;
        s->winner = 1 - t;
        SAY("[WF] the %s wins, %d tickets left\n", s->winner ? "east" : "west", s->tickets[s->winner]);
        break;
    }
}
