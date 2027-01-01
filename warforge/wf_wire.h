/* wf_wire.h -- what the server tells one player, twenty times a second, in one datagram.
 *
 * Eighty soldiers and twenty-nine machines do not fit, so nobody is told everything at once. Always: the round, the flags, who is
 * alive, yourself. Then, in order of what you are owed: a thing near you is owed news quickly, a far one slowly, and being
 * told pays the debt. What just happened (shots, blasts, deaths) goes out in three packets running, numbered, so that losing
 * one loses nothing. Bots get exactly the same bytes. */
#ifndef WF_WIRE_H
#define WF_WIRE_H
#include "../engine/sp_track.h"
#include "wf_sim.h"

#define WF_VERSION 1
#define WF_NEWS_EVENTS 32
#define WF_NEWS_ROWS 6

typedef struct {
    int team, alive, kit, slot, ride, seat, hp;
    int mag, mags, alt_mag, alt_mags;            /* the gun in hand (or at this seat), and the other */
    int reload_ms, alt_reload_ms, respawn_ms, outside_ms;
    int kills, deaths, score;
    float pos[3], vel[3];
} WfMe;
typedef struct { int id, kit, slot, firing, sights, chute, moving, grounded; float pos[3], vel[3], yaw, pitch; } WfManNews;
typedef struct { int slot, kind, team, landed, firing[2], crew[2], hp; float pos[3], vel[3], yaw, pitch, roll, aim_yaw, aim_pitch, throttle; } WfCarNews;       /* hp 0..255 of full */
typedef struct { uint16_t seq; int type, a, b, w; float p[3], q[3]; } WfEventNews;
typedef struct { int id, kills, deaths, score; } WfRow;
typedef struct {
    int phase, winner, tickets[2], results_ms;
    struct { int owner, way; } flag[WF_FLAGS];   /* way -100 west .. 100 east */
    uint8_t on_foot[WF_PLAYERS + 1], alive[WF_PLAYERS + 1], present[WF_PLAYERS + 1], team[WF_PLAYERS + 1], car_live[WF_PADS];
    WfMe me;
    int men, cars, events, rows;
    WfManNews man[WF_PLAYERS];
    WfCarNews car[WF_PADS];
    WfEventNews ev[WF_NEWS_EVENTS];
    WfRow row[WF_NEWS_ROWS];
} WfNews;

int wf_pack(WfSim *s, int id, uint8_t *out, int cap);
int wf_unpack(const uint8_t *buf, int len, WfNews *n);                   /* 0 = not one of ours */

/* ---- what a player remembers of everything it was ever told: bots and the view both play from this ---- */
typedef struct { SpTrack at; WfManNews last; uint32_t told_ms; } WfSeenMan;
typedef struct { SpTrack at, aim; WfCarNews last; uint32_t told_ms; } WfSeenCar;
typedef struct {
    int have, me;
    WfNews now;                                  /* the latest, whole */
    WfSeenMan man[WF_PLAYERS + 1];
    WfSeenCar car[WF_PADS];
    WfRow row[WF_PLAYERS + 1];
    SpTrack self;
    uint16_t done[128];                          /* events already handed on */
    int done_at;
} WfSeen;

/* Takes a snapshot in. fresh gets the events not seen before (up to WF_NEWS_EVENTS); returns how many, or -1 if it was not ours. */
int wf_seen_take(WfSeen *s, int me, const uint8_t *buf, int len, uint32_t now_ms, WfEventNews *fresh);
#endif
