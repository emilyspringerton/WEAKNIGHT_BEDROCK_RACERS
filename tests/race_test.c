/* race_test.c -- the port drives the same race. Every number in GOLDEN was printed by SHANKPIT's own race_director_test
 * (commit 69cb2c9): the same bots, in the same cars, on the same tracks, through its 5000-line physics header and 100-player
 * match state, built with tests/pinned_math.h as this is. Here they come out of racers/ on engine/. The tracks SHANKPIT does not
 * have are held to being drivable instead: clear, not too steep, and finished by every bot with nobody put back on the road. If one moves, the handling or the rules changed: say so on purpose. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../racers/race_director.h"
#include "../racers/racebot_drive.h"
#include "../engine/sp_chassis.h"

/* by track id; only these two are still the same road in both games (racers/rules/brr_tracks.prn) */
static const struct { int ticks; unsigned int best; } GOLDEN[3] = { { 10933, 54496 }, { 0, 0 }, { 12852, 100352 } };

static RaceDirector D;
static RacebotState bots[RACE_MAX_CARS + 1];
static uint32_t now = 1000;
static int fails = 0, recoveries = 0, air = 0;
static float top_air = 0.0f;
static uint32_t flash[RACE_MAX_CARS + 1];
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void add(int i) { race_director_join(&D, i); racebot_reset(&bots[i], i); }
static void tick(void) {
    for (int i = 1; i <= RACE_MAX_CARS; i++) {
        Racer *r = &D.r[i];
        memset(&r->cmd, 0, sizeof r->cmd);
        if (!r->present || !r->seated) continue;
        const SpBody *b = &r->car.body;
        RacebotOut o = racebot_drive(&bots[i], &D.track, b->x, b->z, b->yaw, rally_car_kmh(&r->car),
                                     rally_surface_grip_permille(race_track_surface_at(&D.track, b->x, b->z)),
                                     D.phase == RACE_PHASE_RACING, now);
        r->cmd.fwd = o.fwd; r->cmd.str = o.steer;
        if (o.handbrake) r->cmd.buttons |= RACE_BTN_HANDBRAKE;
        if (D.phase != RACE_PHASE_RACING) continue;
        if (r->recover_flash_until != flash[i] && r->recover_flash_until > now) recoveries++;
        flash[i] = r->recover_flash_until;
        if (!b->grounded) { air++; top_air = fmaxf(top_air, b->y - sp_world_ground(&D.world, b->x, b->z) - sp_chassis_ride(&RALLY_CHASSIS)); }
    }
    race_director_tick(&D, now);
    now += RALLY_TICK_MS;
}
static int until(int phase, int max) {
    for (int t = 0; t < max; t++) { if (D.phase == phase) return t; tick(); }
    return -1;
}
static void start(int mode, int track, int racers) {
    D.quiet = 1;
    CHECK(race_director_init(&D, mode, track, now));
    for (int i = 1; i <= racers; i++) add(i);
}
static int full_race(int mode, int track, int racers, unsigned int *best) {
    start(mode, track, racers);
    CHECK(until(RACE_PHASE_GRID, 2000) >= 0);
    float x0 = D.r[1].car.body.x;
    CHECK(until(RACE_PHASE_RACING, 1000) > 0);
    CHECK(fabsf(D.r[1].car.body.x - x0) < 0.01f);                 /* held */
    CHECK(D.r[1].car.rpm > 2000.0f);                              /* and revving */
    recoveries = air = 0; top_air = 0.0f;
    int ticks = until(RACE_PHASE_RESULTS, 60 * 60 * 15);
    *best = 0;
    for (int i = 1; i <= racers; i++) if (D.r[i].best_lap_ms && (!*best || D.r[i].best_lap_ms < *best)) *best = D.r[i].best_lap_ms;
    return ticks;
}

/* what has to be true of any road before anyone drives on it */
static void roads(void) {
    for (int id = 0; id < brr_track_count(); id++) {
        RaceTrack t;
        SpWorld w;
        memset(&w, 0, sizeof w);
        CHECK(race_track_load(&t, id) && race_scene_load(&w, t.scene));
        CHECK(strcmp(race_track_name(id), "TRACK"));
        if (brr_track_shared(id) >= 0) { race_scene_free(&w); continue; }
        float steepest = 0.0f, bump = 0.0f, tight = 1e9f;
        for (float s = 0.0f; s < t.total; s += 4.0f) {
            float x, z, yaw, ax, az, bx, bz, x1, z1;
            race_track_point_at(&t, s, &x, &z, &yaw);
            race_track_point_at(&t, s - 40.0f, &ax, &az, NULL);
            race_track_point_at(&t, s + 40.0f, &bx, &bz, NULL);
            if (w.terrain.heights) {
                steepest = fmaxf(steepest, fabsf(sp_world_ground(&w, bx, bz) - sp_world_ground(&w, ax, az)) / 80.0f);
                bump = fmaxf(bump, fabsf(sp_world_ground(&w, x, z) - race_track_road_y(&t, s)));
            }
            for (float d = 0.0f; d < t.total; d += 40.0f) {                 /* no two parts of the road run into each other */
                race_track_point_at(&t, d, &x1, &z1, NULL);
                float gap = fabsf(fmodf(d - s + t.total * 1.5f, t.total) - t.total * 0.5f);
                if (gap > 400.0f) tight = fminf(tight, sqrtf((x1 - x) * (x1 - x) + (z1 - z) * (z1 - z)));
            }
            for (int i = 0; i < w.box_count; i++) {                          /* and nothing solid stands in it */
                const SpBox *b = &w.boxes[i];
                float dx = fmaxf(0.0f, fabsf(x - b->x) - b->w * 0.5f), dz = fmaxf(0.0f, fabsf(z - b->z) - b->d * 0.5f);
                if (sqrtf(dx * dx + dz * dz) < t.half_w) { CHECK(!"something solid is standing in the road"); printf("  %s at %.0f, %.0f\n", race_track_name(id), b->x, b->z); s = t.total; break; }
            }
        }
        printf("%-13s %.0f units, %d solid things clear of it, steepest %.0f in 100, land within %.1f of the road, legs %.0f apart\n", race_track_name(id), t.total, w.box_count, steepest * 100.0f, bump, tight);
        CHECK(tight > t.half_w * 2.0f + 40.0f);
        if (w.terrain.heights && !brr_jump_count(id)) CHECK(steepest < 0.12f && bump < 2.0f);
        race_scene_free(&w);
    }
}
int main(void) {
    unsigned int best;
    roads();
    for (int t = 0; t < brr_track_count(); t++) {
        int ticks = full_race(RACE_MODE_CIRCUIT, t, 6, &best), seen = 0;
        printf("%-13s CIRCUIT: %d ticks (%.1f s), best lap %u ms", race_track_name(t), ticks, ticks * 0.016f, best);
        if (brr_track_shared(t) >= 0) { printf("; SHANKPIT %d, %u", GOLDEN[t].ticks, GOLDEN[t].best); CHECK(ticks == GOLDEN[t].ticks && best == GOLDEN[t].best); }
        else printf("; %d recoveries, %.1f s of it in the air, highest %.1f", recoveries, air * 0.016f / 6.0f, top_air);
        printf("\n");
        if (brr_track_shared(t) < 0) CHECK(recoveries == 0 && ticks > 60 * 90 && ticks < 60 * 300);       /* drivable: nobody needs putting back */
        CHECK((top_air > 3.0f) == (brr_jump_count(t) > 0));                                                 /* the jumps throw cars, and nothing else does */
        for (int i = 1; i <= 6; i++) {
            CHECK(D.r[i].status == RACE_CAR_FINISHED);
            seen |= 1 << D.r[i].position;
            if (D.r[i].position == 1) CHECK(D.r[i].total_points == 25);
            for (int j = 1; j <= 6; j++) if (D.r[i].position < D.r[j].position) CHECK(D.r[i].finish_ms <= D.r[j].finish_ms);
        }
        CHECK(seen == 0x7e);
        CHECK(until(RACE_PHASE_LOBBY, 2000) >= 0);                /* the rotation moves on */
        CHECK(D.track.id == race_next_track(t, brr_track_count()));
    }
    {
        int ticks = full_race(RACE_MODE_ELIMINATION, 1, 4, &best), outs = 0;
        for (int i = 1; i <= 4; i++) {
            if (D.r[i].status == RACE_CAR_OUT) { outs++; CHECK(D.r[i].position == 5 - D.r[i].out_order); }
            else CHECK(D.r[i].status == RACE_CAR_FINISHED && D.r[i].position == 1);
        }
        printf("ELIMINATION: %d ticks, %d out\n", ticks, outs);
        CHECK(outs == 3);
    }
    {
        int ticks = full_race(RACE_MODE_TIME_TRIAL, 1, 3, &best);
        printf("TIME TRIAL: %d ticks, best %u ms\n", ticks, best);
        CHECK(ticks == 11250 && best);
        for (int i = 1; i <= 3; i++) if (D.r[i].position == 1) CHECK(D.r[i].best_lap_ms == best);
    }
    {   /* practice: straight out, never ends; a car dumped off the world comes back with no free progress */
        start(RACE_MODE_PRACTICE, 0, 2);
        for (int t = 0; t < 1820; t++) tick();
        CHECK(D.phase == RACE_PHASE_RACING);
        float d0 = D.r[1].dist;
        D.r[1].car.body.x += 600.0f;
        for (int t = 0; t < 240; t++) tick();
        CHECK(race_track_locate(&D.track, D.r[1].car.body.x, D.r[1].car.body.z, -1, 0, NULL, NULL) < D.track.half_w);
        CHECK(fabsf(D.r[1].dist - d0) < 400.0f);
        add(5); tick();
        CHECK(D.r[5].seated);
    }
    {   /* joining mid-race waits; leaving takes the car away */
        start(RACE_MODE_CIRCUIT, 2, 3);
        until(RACE_PHASE_RACING, 3000);
        for (int t = 0; t < 120; t++) tick();
        add(6); tick();
        CHECK(!D.r[6].seated && D.r[6].status == RACE_CAR_WAITING);
        race_director_leave(&D, 2); tick();
        RaceState s;
        race_director_pack(&D, &s, now);
        CHECK(s.car_count == 3 && s.phase == RACE_PHASE_RACING && s.track == 2);
        CHECK(s.cars[2].player == 6 && s.cars[2].status == RACE_CAR_WAITING && !s.cars[2].seated);
    }
    race_director_free(&D);
    printf(fails ? "race_test: %d FAILED\n" : "race_test OK\n", fails);
    return fails != 0;
}
