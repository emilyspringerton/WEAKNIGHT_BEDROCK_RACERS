/* wf_view.h -- one person's view of the battle. It knows what the packets said (WfSeen) and the map; never the server. */
#ifndef WF_VIEW_H
#define WF_VIEW_H
#include "../engine/sp_draw.h"
#include "../engine/sp_game.h"
#include "../engine/sp_input.h"
#include "../engine/sp_menu.h"
#include "wf_sound.h"
#include "wf_wire.h"

#define WF_PUFFS 420
#define WF_TRACERS 48
#define WF_FLYING 48
#define WF_FEED 6

typedef struct { float p[3], v[3], size, grow, life, age, fall; SpColor c; int glow; } WfPuff;
typedef struct { float a[3], b[3]; uint32_t ms; int w; } WfTracer;
typedef struct { int on, w; float p[3], v[3]; uint32_t born; } WfFlying;
typedef struct { int a, b, w; uint32_t ms; } WfFeed;

typedef struct {
    WfSeen see;
    int in_session;
    float yaw, pitch;                            /* where I am looking: mine, not the server's */
    float zoom;                                  /* 0 hip .. 1 sights */
    int slot, kit, spawn, deploy, big_map, scores;
    uint32_t frame_ms;
    float at[3];                                 /* my eyes, or my machine */
    SpCamera cam;
    int first_person;
    float cam_dist, kick, shake, step;
    /* effects */
    WfPuff puff[WF_PUFFS];
    int next_puff;
    WfTracer tracer[WF_TRACERS];
    int next_tracer;
    WfFlying flying[WF_FLYING];
    WfFeed feed[WF_FEED];
    uint32_t hit_ms, hurt_ms, kill_ms, flag_ms, smoke_ms, alive_ms;
    int hit_kill, flag_id, flag_owner, last_mag, was_alive, last_ride;
    float hurt_from;
    WfSound snd;
    /* menu */
    SpMenu menu;
    int bots;
} WfView;

extern const SpView WF_VIEW;
extern const SpColor wf_team_color[3];           /* west, east, nobody */

const char *wf_name(int id);
const char *wf_weapon_name(int w);
SpPose wf_car_pose(const WfView *v, int slot, uint32_t now);

/* wf_paint.c */
void wf_paint_load(void);
void wf_paint_free(void);
void wf_paint_field(const WfView *v, uint32_t now);
void wf_paint_man(const float p[3], float yaw, float pitch, int team, int w, int moving, int chute, uint32_t now);
void wf_paint_car(const SpPose *p, const SpPose *aim, const WfCarNews *c, uint32_t now);
void wf_paint_hand(const WfView *v, uint32_t now);                             /* the gun in front of you */
void wf_paint_map(int big);                                                   /* the map's picture, at its place on the HUD */
/* wf_hud.c */
void wf_hud(const WfView *v, uint32_t now);
#endif
