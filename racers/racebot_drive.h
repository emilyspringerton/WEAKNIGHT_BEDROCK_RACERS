/* racebot_drive.h -- a BEDROCK RACERS bot's hands and feet: from where its car is to the stick it pushes.
 *
 * The bot is a real client (racers.c's SpBot): it sees only the snapshot any player gets, and answers with an ordinary
 * SpCmd. From SHANKPIT packages/simulation/racebot_drive.h.
 * This header does the measuring -- where along the line the car is, the heading to a lookahead point, the sharpest
 * turn inside the braking window -- and asks PARENA (racebot_rules.prn) what to do about it. rally_car_test-style
 * headless tests drive the same function, so a bot that laps in the test laps on the server.
 *
 * Output steer follows the SpCmd str axis: + = right. */
#ifndef RACERS_RACEBOT_DRIVE_H
#define RACERS_RACEBOT_DRIVE_H

#include "race_track.h"

typedef struct {
    int slot;                    /* which driver this is (skill), any small int */
    int seg;                     /* last located segment (-1 = unknown) */
    unsigned int stuck_since;
    unsigned int reverse_until;
    float target_kmh;            /* last decision, for logs */
} RacebotState;

typedef struct {
    float fwd;      /* -1..1: + throttle, - brake (and reverse from a standstill) */
    float steer;    /* -1..1, + = right */
    int handbrake;
} RacebotOut;

static inline void racebot_reset(RacebotState *s, int slot) {
    s->slot = slot; s->seg = -1; s->stuck_since = 0; s->reverse_until = 0; s->target_kmh = 0.0f;
}

/* the fastest to be going at s for every bend up to the braking distance: each one's own limit, plus what can be lost by then */
static inline int racebot_curve_kmh(const RaceTrack *t, float s, int ikmh, int grip_pm, int skill_pm) {
    const float span = 80.0f;
    float best = 1e9f, window = (float)racebot_brake_window(ikmh);
    for (float d = 0.0f; d <= window; d += 16.0f) {
        float y0, y1;
        race_track_point_at(t, s + d - span * 0.5f, NULL, NULL, &y0);
        race_track_point_at(t, s + d + span * 0.5f, NULL, NULL, &y1);
        float bend = fabsf(race_wrap_deg(y1 - y0)) * (3.14159265358979323846f / 180.0f), radius = bend > 0.02f ? span / bend : 4000.0f;
        float v2 = (float)(brr_bot_corner_kmh2((int)radius, grip_pm, skill_pm) + brr_bot_brake_kmh2((int)d, grip_pm));
        if (v2 < best) best = v2;
    }
    return (int)sqrtf(best);
}

/* grip_pm: the tyre grip of the surface under the car (rally_surface_grip_permille); can_go: the lights are green */
static inline RacebotOut racebot_drive(RacebotState *st, const RaceTrack *t, float x, float z, float yaw, float kmh,
                                       int grip_pm, int can_go, unsigned int now_ms) {
    RacebotOut o = { 0.0f, 0.0f, 0 };
    int seg; float frac;
    race_track_locate(t, x, z, st->seg, st->seg >= 0 ? 2 : 0, &seg, &frac);
    st->seg = seg;
    float s = race_track_s(t, seg, frac);
    int ikmh = (int)kmh;

    float tx, tz;
    race_track_point_at(t, s + (float)racebot_lookahead(ikmh), &tx, &tz, NULL);
    float want = race_yaw_of_dir(tx - x, tz - z);
    float err = race_wrap_deg(want - yaw);          /* + = the point is to the LEFT (yaw grows left) */
    int err_ddeg = (int)(err * 10.0f);

    float turn = race_track_turn_ahead(t, s, (float)racebot_brake_window(ikmh));
    int target = racebot_corner_kmh((int)turn, grip_pm, racebot_skill_pm(st->slot));
    if (brr_track_shared(t->id) < 0 && brr_track_smooth(t->id) > 1) target = racebot_curve_kmh(t, s, ikmh, grip_pm, racebot_skill_pm(st->slot));
    /* pointing well off the line (after a spin, a recovery) -- go gently until it is straight again */
    if (fabsf(err) > 45.0f && target > 45) target = 45;
    st->target_kmh = (float)target;

    o.steer = -(float)racebot_steer_pm(err_ddeg) * 0.001f;   /* left error -> steer left (negative) */
    o.fwd = (float)(racebot_throttle_pm(ikmh, target) - racebot_brake_pm(ikmh, target)) * 0.001f;
    o.handbrake = racebot_handbrake(err_ddeg, ikmh);
    if (!can_go) { o.fwd = 0.6f; o.handbrake = 0; st->stuck_since = 0; return o; }   /* rev on the grid */

    /* stuck against something: back out, steering the other way */
    if (now_ms < st->reverse_until) {
        o.fwd = -1.0f; o.steer = -o.steer; o.handbrake = 0;
        return o;
    }
    if (o.fwd > 0.3f && kmh < 4.0f) {
        if (!st->stuck_since) st->stuck_since = now_ms ? now_ms : 1;
        else if (now_ms - st->stuck_since > (unsigned int)racebot_unstick_ms()) {
            st->reverse_until = now_ms + (unsigned int)racebot_reverse_ms();
            st->stuck_since = 0;
        }
    } else {
        st->stuck_since = 0;
    }
    return o;
}

#endif /* RACERS_RACEBOT_DRIVE_H */
