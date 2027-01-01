/* net_race_test.c -- the whole stack with no window: the real server, six bots as real UDP clients, a real lap. Runs the
 * server's ticks as fast as the bots can answer, so a race takes seconds. Also: two sims in one process do not touch. */
#include <stdio.h>
#include <string.h>
#include "../engine/sp_host.h"
#include "../racers/race_director.h"

extern const SpGame BEDROCK_RACERS;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void) {
    static SpServer s, other;
    static SpBots b;
    SpArgs a; memset(&a, 0, sizeof a);
    sp_arg_set(&a, "track", "ring"); sp_arg_set(&a, "mode", "timetrial"); sp_arg_set(&a, "quiet", "1");
    CHECK(sp_net_init());
    CHECK(sp_server_open(&s, &BEDROCK_RACERS, &a, "127.0.0.1", 0));
    sp_arg_set(&a, "track", "city"); sp_arg_set(&a, "mode", "practice");
    CHECK(sp_server_open(&other, &BEDROCK_RACERS, &a, "127.0.0.1", 0));
    CHECK(sp_bots_open(&b, &BEDROCK_RACERS, "127.0.0.1", sp_sock_port(s.sock), 6));
    const RaceDirector *d = (const RaceDirector *)s.sim, *o = (const RaceDirector *)other.sim;
    CHECK(d->track.id == 1 && d->mode == RACE_MODE_TIME_TRIAL && o->track.id == 2 && o->mode == RACE_MODE_PRACTICE);
    uint32_t bot_clock = 1, t0 = sp_now_ms();
    int laps = 0;
    while (sp_since(sp_now_ms(), t0) < 60000) {
        sp_bots_pump(&b, bot_clock += RALLY_TICK_MS);            /* the bots' clock runs with the sim, not the wall */
        sp_server_step(&s);
        sp_server_step(&other);
        laps = 0;
        for (int i = 1; i <= 6; i++) laps += d->r[i].laps_done;
        if (laps >= 12) break;
    }
    unsigned best = 0;
    for (int i = 1; i <= 6; i++) if (d->r[i].best_lap_ms && (!best || d->r[i].best_lap_ms < best)) best = d->r[i].best_lap_ms;
    printf("net race: %d players, %d laps in %u ticks, best lap %.2f s, %u ms of wall clock\n", sp_server_players(&s), laps, s.tick, best / 1000.0f, sp_since(sp_now_ms(), t0));
    CHECK(sp_server_players(&s) == 6 && laps >= 12 && best > 14000 && best < 22000);
    CHECK(o->phase == RACE_PHASE_LOBBY && o->track.id == 2);
    sp_bots_close(&b); sp_server_close(&s); sp_server_close(&other);
    printf(fails ? "net_race_test: %d FAILED\n" : "net_race_test OK\n", fails);
    return fails != 0;
}
