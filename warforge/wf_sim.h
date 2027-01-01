/* wf_sim.h -- the battle, as the server owns it. Metres, seconds, degrees; yaw 0 faces -Z and grows to the left, + pitch looks
 * up. Every number is a rule (rules/wf_rules.prn). Everything that changes is in the struct. */
#ifndef WF_SIM_H
#define WF_SIM_H
#include "../engine/sp_chassis.h"
#include "../engine/sp_game.h"
#include "wf_map.h"

#define WF_PLAYERS 80
#define WF_PADS 29               /* 12 at each base, one at each flag; a vehicle's slot is its pad */
#define WF_SHOTS 160
#define WF_EVENTS 512
#define WF_DT 0.016f
#define WF_EYE 1.65f
#define WF_TALL 1.8f

enum { WF_FIRE = 1, WF_ALT = 2, WF_JUMP = 4, WF_SPRINT = 8, WF_USE = 16, WF_RELOAD = 32, WF_DOWN = 64, WF_SEAT = 128, WF_SLOT2 = 256 };
#define WF_KIT_SHIFT 9           /* 2 bits */
#define WF_SPAWN_SHIFT 11        /* 3 bits: a flag, or WF_HOME */
#define WF_HOME 7
enum { WF_JEEP, WF_TANK, WF_PLANE, WF_HELI };
enum { WF_RIFLE, WF_CARBINE, WF_SMG, WF_SNIPER, WF_GRENADE, WF_ROCKET, WF_WRENCH, WF_CANNON, WF_MG, WF_WINGS, WF_BOMB, WF_POD, WF_CRASH, WF_OUTSIDE };
enum { WF_PHASE_BATTLE, WF_PHASE_RESULTS };
enum { WF_EV_NONE, WF_EV_SHOT, WF_EV_LAUNCH, WF_EV_BOOM, WF_EV_KILL, WF_EV_HIT, WF_EV_HURT, WF_EV_FLAG };

typedef struct { int mag, mags; uint32_t ready_ms, reload_ms; } WfGun;       /* reload_ms: when it will be done; 0 = it is not reloading */

typedef struct {
    int present, team, alive, kit, slot;
    SpCmd cmd;
    uint32_t prev;               /* last tick's buttons */
    float pos[3], vel[3], yaw, pitch;
    int grounded, chute, sights, moving;
    float hp;
    WfGun gun[2];
    int ride, seat;              /* vehicle slot or -1 */
    uint32_t respawn_ms, shield_ms, hurt_ms, fired_ms, supply_ms, outside_ms;
    int last_by, last_with;      /* who hurt them last, and how: a crash is their kill */
    int kills, deaths, score;
    float mended;
} WfSoldier;

typedef struct {
    int live, kind, team, moved;
    float pos[3], vel[3], yaw, pitch, roll;
    float hp, throttle, spool;   /* spool: a helicopter's rotor, 0..1 */
    float aim_yaw, aim_pitch;    /* the turret, in the world */
    int crew[2];                 /* player ids, 0 = empty */
    int landed;
    WfGun gun[2][2];             /* by seat, by trigger */
    uint32_t empty_ms, respawn_ms, fired_ms[2], outside_ms;
    int last_by, last_with;
} WfVehicle;

typedef struct { int live, weapon, owner, team, from; float pos[3], vel[3]; uint32_t born_ms; } WfShot;     /* from: the vehicle it left, -1 */

typedef struct {
    int type, to;                /* to: for that player only; 0 = everyone who could tell */
    uint32_t seq, tick;
    int a, b, w;
    float p[3], q[3];
} WfEvent;

typedef struct { int owner; float way; int men[2]; } WfFlag;                 /* owner -1 nobody; way -1000 west .. 1000 east */

typedef struct {
    const WfMap *map;
    uint32_t now, tick, rng;
    int phase, rounds, quiet;
    uint32_t phase_ms, bleed_ms;
    int tickets[2], winner;
    WfFlag flag[WF_FLAGS];
    WfSoldier man[WF_PLAYERS + 1];
    WfVehicle car[WF_PADS];
    WfShot shot[WF_SHOTS];
    WfEvent ev[WF_EVENTS];
    uint32_t ev_seq;             /* the next one's; events live in ev[seq % WF_EVENTS] */
    float owed[WF_PLAYERS + 1][WF_PLAYERS + 1 + WF_PADS];     /* wf_wire.c: how much each player is due news of each thing */
    int row[WF_PLAYERS + 1];     /* and which score rows come next */
} WfSim;

void wf_sim_init(WfSim *s, uint32_t seed, uint32_t now);
void wf_sim_join(WfSim *s, int id);
void wf_sim_leave(WfSim *s, int id);
void wf_sim_tick(WfSim *s, uint32_t now);

/* wf_vehicles.c */
void wf_vehicle_spawn(WfSim *s, int pad);
void wf_vehicle_tick(WfSim *s, int i);
const float *wf_vehicle_half(int kind);          /* half width, height, length */
float wf_vehicle_base(int kind);                 /* from the ground to its middle, standing */
void wf_vehicle_muzzle(const WfVehicle *v, int seat, int alt, float p[3], float *yaw, float *pitch);
/* wf_sim.c, for wf_vehicles.c */
void wf_wreck(WfSim *s, int car, int by, int weapon);
void wf_hurt_vehicle(WfSim *s, int car, float amount, int by, int weapon);
void wf_hurt_soldier(WfSim *s, int id, float amount, int by, int weapon, const float *from);
WfEvent *wf_event(WfSim *s, int type);

static inline void wf_dir(float yaw, float pitch, float d[3]) {
    float y = yaw * 0.01745329252f, p = pitch * 0.01745329252f;
    d[0] = -sinf(y) * cosf(p); d[1] = sinf(p); d[2] = -cosf(y) * cosf(p);
}
static inline float wf_wrap(float a) { a = fmodf(a, 360.0f); return a > 180.0f ? a - 360.0f : (a <= -180.0f ? a + 360.0f : a); }
static inline float wf_toward(float v, float want, float step) { float d = want - v; return d > step ? v + step : (d < -step ? v - step : want); }
static inline float wf_turn(float a, float want, float step) { return wf_wrap(a + wf_toward(0.0f, wf_wrap(want - a), step)); }
#endif
