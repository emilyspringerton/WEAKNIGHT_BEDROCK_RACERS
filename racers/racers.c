/* racers.c -- BEDROCK RACERS, as the engine sees it: a sim, a bot and a view. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/sp_game.h"
#include "race_director.h"
#include "racebot_drive.h"
#ifndef SP_HEADLESS
#include "race_view.h"
#endif

/* ---- the sim: race_director.h ---- */
static int pick(const SpArgs *a, const char *key, const char *const *names, int n) {        /* a name or a number */
    const char *v = sp_arg(a, key, "0");
    for (int i = 0; i < n; i++) if (!strcmp(v, names[i])) return i;
    return atoi(v);
}
static void *sim_create(const SpArgs *args, uint32_t now) {
    static const char *const modes[] = { "circuit", "elimination", "timetrial", "practice" };
    static const char *const tracks[] = { "stadium", "ring", "city", "pass", "dust", "docks" };
    RaceDirector *d = (RaceDirector *)calloc(1, sizeof *d);
    if (!d) return NULL;
    d->quiet = sp_arg_int(args, "quiet", 0);
    if (race_director_init(d, pick(args, "mode", modes, 4), pick(args, "track", tracks, 6), now)) return d;
    free(d);
    return NULL;
}
static void sim_destroy(void *s) { race_director_free((RaceDirector *)s); free(s); }
static void sim_join(void *s, int p) { race_director_join((RaceDirector *)s, p); }
static void sim_leave(void *s, int p) { race_director_leave((RaceDirector *)s, p); }
static void sim_command(void *s, int p, const SpCmd *c) { ((RaceDirector *)s)->r[p].cmd = *c; }
static void sim_tick(void *s, uint32_t now) { race_director_tick((RaceDirector *)s, now); }
static int sim_snapshot(void *s, int player, uint8_t *out, int cap, uint32_t now) {
    RaceState rs;
    (void)player;                                    /* everyone may see everything in a race */
    if (cap < (int)sizeof rs) return 0;
    race_director_pack((const RaceDirector *)s, &rs, now);
    memcpy(out, &rs, sizeof rs);
    return (int)sizeof rs;
}
static const SpSim SIM = { sim_create, sim_destroy, sim_join, sim_leave, sim_command, sim_tick, sim_snapshot };
typedef char race_state_fits_a_datagram[sizeof(RaceState) <= SP_MAX_SNAPSHOT ? 1 : -1];

/* ---- a bot: what the snapshot says, racebot_drive.h, an ordinary command ---- */
typedef struct { RacebotState drive; RaceTrack track; int loaded, seat, have, me; RaceState rs; } Bot;
static void *bot_create(int seat) {
    Bot *b = (Bot *)calloc(1, sizeof *b);
    if (!b) return NULL;
    b->seat = seat;
    b->loaded = -1;
    racebot_reset(&b->drive, seat);
    return b;
}
static void bot_destroy(void *b) { free(b); }
static void bot_snapshot(void *p, int player, const uint8_t *buf, int len) {
    Bot *b = (Bot *)p;
    if (len != (int)sizeof b->rs) return;
    memcpy(&b->rs, buf, sizeof b->rs);
    b->me = player;
    b->have = b->rs.car_count <= RACE_MAX_CARS;
}
static void bot_think(void *p, uint32_t now, SpCmd *cmd) {
    Bot *b = (Bot *)p;
    if (!b->have) return;
    if (b->loaded != b->rs.track) {
        if (!race_track_load(&b->track, b->rs.track)) return;
        b->loaded = b->rs.track;
        racebot_reset(&b->drive, b->seat);
    }
    for (int k = 0; k < b->rs.car_count; k++) {
        const RaceCarState *c = &b->rs.cars[k];
        if (c->player != b->me || !c->seated) continue;
        int go = b->rs.phase == RACE_PHASE_RACING && c->status == RACE_CAR_RACING;
        RacebotOut o = racebot_drive(&b->drive, &b->track, c->x, c->z, c->yaw, c->kmh_x10 * 0.1f, rally_surface_grip_permille(c->surface), go, now);
        if (b->rs.phase == RACE_PHASE_LOBBY || b->rs.phase == RACE_PHASE_RESULTS || (b->rs.phase == RACE_PHASE_RACING && !go)) o.fwd = 0.0f;
        cmd->fwd = o.fwd;
        cmd->str = o.steer;
        if (o.handbrake) cmd->buttons |= RACE_BTN_HANDBRAKE;
    }
}
static const SpBot BOT = { bot_create, bot_destroy, bot_snapshot, bot_think };

const SpGame BEDROCK_RACERS = {
    .name = "BEDROCK RACERS", .version = RACE_VERSION, .default_port = 6977, .max_players = RACE_MAX_CARS,
    .tick_ms = RALLY_TICK_MS, .snapshot_every = 2, .sim = &SIM, .bot = &BOT,
#ifndef SP_HEADLESS
    .view = &RACE_VIEW,
#endif
};
