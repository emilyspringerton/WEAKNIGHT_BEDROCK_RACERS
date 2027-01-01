/* race_director.h -- the server's race: who is in which car, the lights, the laps, the order, the flag, the results, the
 * next track. From SHANKPIT packages/simulation/race_director.h, which ran over the FPS's players and vehicle slots; here a
 * racer owns its car and there is nothing else. WHEN and WHO are PARENA (race_rules.prn), WHERE is PARENA (race_tracks.prn).
 *
 *   LOBBY: everyone held on the grid, engines running, waiting for racers
 *   GRID, COUNTDOWN: held; lights 3-2-1-GO
 *   RACING: progress along the centreline (a shortcut cannot fool it), laps, order, elimination, recovery, bumps, the flag
 *   RESULTS: order and points, then the next track and back to the LOBBY
 *
 * It cannot tell a person from a bot and does not try. Everything is in the struct: run as many as you like. */
#ifndef RACERS_RACE_DIRECTOR_H
#define RACERS_RACE_DIRECTOR_H
#include "../engine/sp_game.h"
#include "race_scenes.h"
#include "race_state.h"
#include "race_track.h"
#include "rally_car.h"

typedef struct {
    int present;                 /* a player is connected with this id */
    SpCmd cmd;
    int seated;                  /* has a car */
    RallyCar car;
    int grid_slot, status, seg;
    float dist;                  /* laps done * lap + progress; negative behind the line at the start */
    int laps_done;
    uint32_t lap_start_ms, last_lap_ms, best_lap_ms, finish_ms;
    uint32_t off_since, stuck_since, recover_flash_until, reset_cooldown_until;
    int out_order;               /* elimination: 1 = first out */
    int position, points, total_points;
    int reset_prev;
} Racer;

typedef struct {
    int mode, phase, quiet;
    RaceTrack track;
    SpWorld world;
    uint32_t phase_start_ms, lobby_open_ms, race_start_ms, first_finish_ms;
    int laps_target, finished_count, out_count, leader_laps, races_run;
    Racer r[RACE_MAX_CARS + 1];  /* by player id, 1.. */
} RaceDirector;

int race_director_init(RaceDirector *d, int mode, int track, uint32_t now);
void race_director_free(RaceDirector *d);
void race_director_join(RaceDirector *d, int player);
void race_director_leave(RaceDirector *d, int player);
void race_director_tick(RaceDirector *d, uint32_t now);
void race_director_pack(const RaceDirector *d, RaceState *out, uint32_t now);
const char *race_mode_name(int mode);
#endif
