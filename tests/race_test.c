/* race_test.c -- the port drives the same race. Every number in GOLDEN was printed by SHANKPIT's own race_director_test
 * (commit 69cb2c9): the same bots, in the same cars, on the same tracks, through its 5000-line physics header and 100-player
 * match state, built with tests/pinned_math.h as this is. Here they come out of racers/ on engine/. If one moves, the handling or the rules changed: say so on purpose. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../racers/race_director.h"
#include "../racers/racebot_drive.h"

static const struct { int ticks; unsigned int best; } GOLDEN[3] = { { 10933, 54496 }, { 6195, 15904 }, { 12852, 100352 } };

static RaceDirector D;
static RacebotState bots[RACE_MAX_CARS + 1];
static uint32_t now = 1000;
static int fails = 0;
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
    int ticks = until(RACE_PHASE_RESULTS, 60 * 60 * 15);
    *best = 0;
    for (int i = 1; i <= racers; i++) if (D.r[i].best_lap_ms && (!*best || D.r[i].best_lap_ms < *best)) *best = D.r[i].best_lap_ms;
    return ticks;
}

int main(void) {
    unsigned int best;
    for (int t = 0; t < race_track_count(); t++) {
        int ticks = full_race(RACE_MODE_CIRCUIT, t, 6, &best), seen = 0;
        printf("%-13s CIRCUIT: %d ticks (%.1f s), best lap %u ms; SHANKPIT %d, %u\n", race_track_name(t), ticks, ticks * 0.016f, best, GOLDEN[t].ticks, GOLDEN[t].best);
        CHECK(ticks == GOLDEN[t].ticks && best == GOLDEN[t].best);
        for (int i = 1; i <= 6; i++) {
            CHECK(D.r[i].status == RACE_CAR_FINISHED);
            seen |= 1 << D.r[i].position;
            if (D.r[i].position == 1) CHECK(D.r[i].total_points == 25);
            for (int j = 1; j <= 6; j++) if (D.r[i].position < D.r[j].position) CHECK(D.r[i].finish_ms <= D.r[j].finish_ms);
        }
        CHECK(seen == 0x7e);
        CHECK(until(RACE_PHASE_LOBBY, 2000) >= 0);                /* the rotation moves on */
        CHECK(D.track.id == race_next_track(t, race_track_count()));
    }
    {
        int ticks = full_race(RACE_MODE_ELIMINATION, 1, 4, &best), outs = 0;
        for (int i = 1; i <= 4; i++) {
            if (D.r[i].status == RACE_CAR_OUT) { outs++; CHECK(D.r[i].position == 5 - D.r[i].out_order); }
            else CHECK(D.r[i].status == RACE_CAR_FINISHED && D.r[i].position == 1);
        }
        printf("ELIMINATION: %d ticks, %d out\n", ticks, outs);
        CHECK(outs == 3 && ticks == 3182);
    }
    {
        int ticks = full_race(RACE_MODE_TIME_TRIAL, 1, 3, &best);
        printf("TIME TRIAL: %d ticks, best %u ms\n", ticks, best);
        CHECK(ticks == 11250 && best == 15808);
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
