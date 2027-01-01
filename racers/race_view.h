/* race_view.h -- what one person sees and hears of a race. It knows only the snapshots (race_state.h) and its own copy of
 * the scenery; it never looks at the server, even when the server is in the same process. */
#ifndef RACERS_RACE_VIEW_H
#define RACERS_RACE_VIEW_H
#include "../engine/sp_draw.h"
#include "../engine/sp_game.h"
#include "../engine/sp_world.h"
#include "engine_dsp.h"
#include "race_state.h"
#include "race_track.h"

typedef struct { float x, y, z, yaw, pitch, roll, steer; } CarPose;
typedef struct {
    int live;
    uint32_t at_ms;              /* when the last snapshot of it came */
    CarPose snap, drawn;
    float vx, vz, yaw_rate;      /* per millisecond */
    float ex, ey, ez, eyaw;      /* how far off the drawing was then; it melts away */
} CarTrack;

typedef struct {
    int have, me, in_session;
    RaceState rs;
    RaceTrack trk;
    int trk_loaded;              /* the scene in `world` and `mesh`; -1 = none */
    SpWorld world;
    int mesh;
    CarTrack car[RACE_MAX_CARS + 1];
    /* input */
    float clutch;
    /* camera */
    float cam_yaw;
    uint32_t cam_ms;
    int cam_on;                  /* the player it follows, 0 = the flyover */
    /* sound */
    EngineDsp eng[4];
    ToneDsp tones;
    int prev_phase, prev_light, prev_status, prev_lap, prev_gear[RACE_MAX_CARS + 1];
    uint32_t go_ms;
    /* menu */
    int row, mode, track, bots;
    uint32_t menu_ms;
    int stick_was;
} RaceView;

extern const SpView RACE_VIEW;
extern const SpColor k_livery[8][2];

const RaceCarState *race_view_mine(const RaceView *v);
const char *race_mode_blurb(int mode);
void race_hud(const RaceView *v, uint32_t now);
void race_paint_scene(const SpWorld *w, const RaceTrack *t);
void race_paint_car(const CarPose *p, const RaceCarState *row, int mine, int marker, uint32_t now);
#endif
