/* sp_chassis.h -- a body on four wheels: gravity, walls, and the ground under each wheel. It has no engine and no steering;
 * a game sets the velocity and calls sp_chassis_settle. From SHANKPIT physics.h (buggy_settle_on_ground,
 * buggy_move_xz_blocked, buggy_sample_wheel_heights), arithmetic unchanged; turned boxes, springs and trailers stayed behind.
 *
 * Yaw 0 faces -Z and grows to the LEFT. Velocities are units per tick. */
#ifndef SP_CHASSIS_H
#define SP_CHASSIS_H
#include <math.h>
#include "sp_world.h"

typedef struct {
    float x, y, z, vx, vy, vz;
    float yaw, pitch, roll;      /* degrees; + pitch = nose up, + roll = left side up */
    int grounded;
} SpBody;

typedef struct {
    float wheelbase, track_width, wheel_radius, clearance;
    float collide_r, step_height, body_height, gravity;
} SpChassis;

static inline float sp_chassis_ride(const SpChassis *c) { return c->wheel_radius + c->clearance; }

/* the road under one wheel whose tyre is at `foot`. A box top within a step is road; a higher one is a wall (*walled). */
static inline float sp_chassis_road_y(const SpChassis *c, const SpWorld *w, float wx, float wz, float foot, int *walled) {
    float h = sp_world_ground(w, wx, wz);
    float reach = foot + c->step_height + 0.15f;
    for (int i = 0; i < w->box_count; i++) {
        const SpBox *b = &w->boxes[i];
        float top = b->y + b->h / 2;
        if (top <= h) continue;
        if (fabsf(wx - b->x) > b->w / 2 || fabsf(wz - b->z) > b->d / 2) continue;
        if (top > reach) { if (b->y - b->h / 2 <= reach) *walled = 1; continue; }
        h = top;
    }
    return h;
}

static inline void sp_chassis_wheels(const SpChassis *c, const SpWorld *w, const SpBody *b, float heights[4]) {
    float r = -b->yaw * (3.14159265358979323846f / 180.0f);
    float fwd_x = sinf(r), fwd_z = -cosf(r), right_x = cosf(r), right_z = sinf(r);
    const float half_wb = c->wheelbase * 0.5f, half_tw = c->track_width * 0.5f;
    const float along[4] = { half_wb, half_wb, -half_wb, -half_wb }, across[4] = { -half_tw, half_tw, -half_tw, half_tw };
    int walled = 0;
    for (int i = 0; i < 4; i++) {
        float wx = b->x + fwd_x * along[i] + right_x * across[i];
        float wz = b->z + fwd_z * along[i] + right_z * across[i];
        int in_wall = 0;
        heights[i] = sp_chassis_road_y(c, w, wx, wz, b->y - sp_chassis_ride(c), &in_wall);
        walled |= in_wall << i;
    }
    if (walled) {                /* a wheel sampled inside a wall stands no lower than the wheels that are not */
        float low = b->y - sp_chassis_ride(c);
        for (int i = 0, any = 0; i < 4; i++) if (!(walled >> i & 1)) { if (!any || heights[i] < low) low = heights[i]; any = 1; }
        for (int i = 0; i < 4; i++) if ((walled >> i & 1) && heights[i] < low) heights[i] = low;
    }
}

/* move by (dx, dz) in steps of a unit, pushed out of boxes; the speed into a wall is lost */
static inline void sp_chassis_move(const SpChassis *c, const SpWorld *w, SpBody *b, float dx, float dz) {
    float dist = sqrtf(dx * dx + dz * dz);
    int steps = (int)(dist / 1.0f) + 1;
    if (steps > 16) steps = 16;
    float sx = dx / (float)steps, sz = dz / (float)steps;
    for (int s = 0; s < steps; s++) {
        b->x += sx; b->z += sz;
        float bottom = b->y - sp_chassis_ride(c);
        float top = bottom + c->body_height;
        for (int i = 0; i < w->box_count; i++) {
            const SpBox *bx = &w->boxes[i];
            if (bx->y + bx->h / 2 <= bottom + c->step_height) continue;
            if (bx->y - bx->h / 2 >= top) continue;
            float ox = (c->collide_r + bx->w / 2) - fabsf(b->x - bx->x);
            float oz = (c->collide_r + bx->d / 2) - fabsf(b->z - bx->z);
            if (ox <= 0.0f || oz <= 0.0f) continue;
            if (ox < oz) { b->x += (b->x > bx->x) ? ox : -ox; b->vx = 0.0f; }
            else { b->z += (b->z > bx->z) ? oz : -oz; b->vz = 0.0f; }
        }
    }
}

/* one tick: fall, move, stand on the four wheels, lean with the ground */
static inline void sp_chassis_settle(const SpChassis *c, const SpWorld *w, SpBody *b) {
    if (!b->grounded) b->vy -= c->gravity;
    b->y += b->vy;
    sp_chassis_move(c, w, b, b->vx, b->vz);
    float h[4];
    sp_chassis_wheels(c, w, b, h);
    float front = 0.5f * (h[0] + h[1]), rear = 0.5f * (h[2] + h[3]), left = 0.5f * (h[0] + h[2]), right = 0.5f * (h[1] + h[3]);
    float pitch = atanf((front - rear) / c->wheelbase) * (180.0f / 3.14159265358979323846f);
    float roll = atanf((left - right) / c->track_width) * (180.0f / 3.14159265358979323846f);
    if (pitch > 28.0f) pitch = 28.0f;
    if (pitch < -28.0f) pitch = -28.0f;
    if (roll > 22.0f) roll = 22.0f;
    if (roll < -22.0f) roll = -22.0f;
    float support_y = (h[0] + h[1] + h[2] + h[3]) * 0.25f + c->wheel_radius + c->clearance;
    if (b->y <= support_y + 0.15f) {
        b->y = support_y;
        b->vy = 0.0f;
        if (w->launch > 0.0f) {          /* it goes on up (or down) the slope it is on: thrown by a ramp, held on a descent */
            float r = -b->yaw * (3.14159265358979323846f / 180.0f), fx = sinf(r), fz = -cosf(r);
            float climb = (front - rear) / c->wheelbase * (b->vx * fx + b->vz * fz) + (right - left) / c->track_width * (b->vz * fx - b->vx * fz);
            b->vy = w->launch * (climb > 1.0f ? 1.0f : (climb < -1.0f ? -1.0f : climb));
        }
        b->grounded = 1;
        b->pitch += (pitch - b->pitch) * 0.35f;
        b->roll += (roll - b->roll) * 0.35f;
    } else {
        b->grounded = 0;
        b->pitch *= 0.995f;
        b->roll *= 0.995f;
    }
}
#endif
