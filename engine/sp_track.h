/* sp_track.h -- something that moves, as a client sees it: a snapshot every so often, drawn smoothly in between. It is carried
 * on at its last speed, and when the next snapshot disagrees the difference melts away instead of jumping. Snapshots of one
 * thing may come at any rate; each track keeps its own time. */
#ifndef SP_TRACK_H
#define SP_TRACK_H
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct { float pos[3], ang[3]; } SpPose;         /* angles in degrees, wrapped by the track */
typedef struct {
    int live;
    uint32_t at_ms;
    SpPose snap, err;
    float vel[3], rate[3];       /* per millisecond */
} SpTrack;

#define SP_TRACK_MELT_MS 70.0f
#define SP_TRACK_GUESS_MS 400.0f /* no news for longer than this: stop guessing */

static inline float sp_wrap180(float d) { d = fmodf(d, 360.0f); return d > 180.0f ? d - 360.0f : (d <= -180.0f ? d + 360.0f : d); }

static inline SpPose sp_track_at(const SpTrack *t, uint32_t now) {
    SpPose p = t->snap;
    int32_t d = (int32_t)(now - t->at_ms);
    float dt = d > 0 ? (float)d : 0.0f, k = expf(-dt / SP_TRACK_MELT_MS);
    if (dt > SP_TRACK_GUESS_MS) dt = SP_TRACK_GUESS_MS;
    for (int i = 0; i < 3; i++) {
        p.pos[i] += t->vel[i] * dt + t->err.pos[i] * k;
        p.ang[i] += t->rate[i] * dt + t->err.ang[i] * k;
    }
    return p;
}
/* vel per millisecond. Further off than `jump` and it is a teleport: no sliding there. */
static inline void sp_track_put(SpTrack *t, uint32_t now, const SpPose *p, const float vel[3], float jump) {
    SpPose was = t->live ? sp_track_at(t, now) : *p;
    float gap = t->live ? (float)(int32_t)(now - t->at_ms) : 0.0f, off = 0.0f;
    for (int i = 0; i < 3; i++) off += fabsf(was.pos[i] - p->pos[i]);
    int cut = !t->live || off > jump;
    for (int i = 0; i < 3; i++) {
        float turned = sp_wrap180(p->ang[i] - t->snap.ang[i]);
        t->rate[i] = (cut || gap < 8.0f || gap > 400.0f || fabsf(turned) > 60.0f) ? 0.0f : turned / gap;
        t->err.pos[i] = cut ? 0.0f : was.pos[i] - p->pos[i];
        t->err.ang[i] = cut ? 0.0f : sp_wrap180(was.ang[i] - p->ang[i]);
        t->vel[i] = vel[i];
    }
    t->snap = *p;
    t->at_ms = now;
    t->live = 1;
}
#endif
