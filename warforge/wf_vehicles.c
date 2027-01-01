/* wf_vehicles.c -- a jeep, a tank, a plane and a helicopter, for hands that have a keyboard and a mouse. The ground ones stand
 * on the engine's four wheels (sp_chassis.h). The flying ones go where you look, as far as their wings allow. */
#include "wf_sim.h"
#include <string.h>
#include "rules/rules.h"

#define G 9.8f
static const SpChassis CHASSIS[2] = {            /* gravity is per tick squared */
    { 2.6f, 1.7f, 0.42f, 0.45f, 1.3f, 0.5f, 1.5f, G * WF_DT * WF_DT },
    { 4.6f, 2.8f, 0.55f, 0.65f, 2.1f, 0.8f, 2.2f, G * WF_DT * WF_DT },
};
const float *wf_vehicle_half(int kind) {
    static const float h[4][3] = { { 0.95f, 0.85f, 1.9f }, { 1.75f, 1.25f, 3.4f }, { 2.2f, 1.0f, 4.2f }, { 1.3f, 1.5f, 4.2f } };
    return h[kind];
}
float wf_vehicle_base(int kind) { return kind == WF_PLANE ? 1.5f : (kind == WF_HELI ? 1.7f : sp_chassis_ride(&CHASSIS[kind])); }

static void load(WfVehicle *v) {
    for (int seat = 0; seat < 2; seat++) for (int alt = 0; alt < 2; alt++) {
        int w = wf_vehicle_weapon(v->kind, seat, alt);
        v->gun[seat][alt].mag = w < 0 ? 0 : wf_weapon_mag(w);
        v->gun[seat][alt].reload_ms = 0;
    }
}
static void pad_at(int pad, float *x, float *z, float *yaw) {
    if (pad >= 24) {                             /* beside a flag, facing the middle of the field */
        int f = pad - 24;
        float fx = (float)wf_flag_x(f), fz = (float)wf_flag_z(f), side = f > 2 ? -1.0f : 1.0f;
        *x = fx + side * 4.0f; *z = fz + side * 30.0f; *yaw = f > 2 ? 90.0f : -90.0f;
        wf_push(x, z, wf_ground(*x, *z), 0.3f, 3.0f, 3.2f);
        return;
    }
    int team = pad >= 12, k = pad % 12;
    float s = team ? -1.0f : 1.0f, px, pz, x0, x1, z0, half;
    wf_runway(team, &x0, &x1, &z0, &half);
    if (k < 4) { px = -890.0f; pz = -52.0f + 13.0f * (float)k; }
    else if (k < 7) { px = -905.0f; pz = 8.0f + 7.0f * (float)(k - 4); }
    else if (k < 10) { px = -1118.0f; pz = 98.0f + 14.0f * (float)(k - 7); }
    else { px = -960.0f; pz = 42.0f + 22.0f * (float)(k - 10); }
    *x = s * px; *z = s * pz; *yaw = team ? 90.0f : -90.0f;
}
void wf_vehicle_spawn(WfSim *s, int pad) {
    WfVehicle *v = &s->car[pad];
    memset(v, 0, sizeof *v);
    v->live = 1;
    v->kind = wf_pad_kind(pad >= 24 ? pad - 12 : pad % 12);
    v->team = pad >= 24 ? s->flag[pad - 24].owner : pad / 12;
    v->hp = (float)wf_vehicle_hp(v->kind);
    pad_at(pad, &v->pos[0], &v->pos[2], &v->yaw);
    v->pos[1] = wf_ground(v->pos[0], v->pos[2]) + wf_vehicle_base(v->kind);
    v->aim_yaw = v->yaw;
    v->landed = 1;
    load(v);
}

static void drive(WfSim *s, WfVehicle *v, const SpCmd *c) {
    const float top = (float)wf_vehicle_speed_cms(v->kind) * 0.01f, pull = (float)wf_vehicle_accel_cmss(v->kind) * 0.01f;
    float d[3];
    wf_dir(v->yaw, 0.0f, d);
    float speed = v->vel[0] * d[0] + v->vel[2] * d[2], fwd = c->fwd, str = c->str;
    int wet = wf_ground(v->pos[0], v->pos[2]) < WF_WATER_Y;
    float want = fwd * (fwd < 0.0f ? top * 0.45f : top) * (wet ? 0.55f : 1.0f) * (v->hp < (float)wf_vehicle_hp(v->kind) * 0.35f ? 0.7f : 1.0f);
    if (v->landed) {
        float rate = fabsf(want) < 0.1f ? pull * 0.7f : (want * speed < 0.0f ? pull * 2.2f : pull);
        speed = wf_toward(speed, want, rate * WF_DT);
        speed -= G * sinf(v->pitch * 0.01745f) * 0.45f * WF_DT;
        float turn = (float)wf_vehicle_turn_degs(v->kind) * WF_DT;
        if (v->kind == WF_JEEP) {                /* wheels steer with the way it is rolling; tracks turn on the spot */
            float k = speed / 9.0f;
            turn *= k > 1.0f ? 1.0f - (speed - 9.0f) / 42.0f : (k < -1.0f ? -1.0f : k);
        } else if (speed < -0.5f) turn = -turn;
        v->yaw = wf_wrap(v->yaw - str * turn);
        wf_dir(v->yaw, 0.0f, d);
        v->vel[0] = d[0] * speed; v->vel[2] = d[2] * speed;
    }
    SpBody b = { v->pos[0], v->pos[1], v->pos[2], v->vel[0] * WF_DT, v->vel[1] * WF_DT, v->vel[2] * WF_DT, v->yaw, v->pitch, v->roll, v->landed };
    sp_chassis_settle(&CHASSIS[v->kind], &s->map->world, &b);
    v->pos[0] = b.x; v->pos[1] = b.y; v->pos[2] = b.z;
    v->vel[0] = b.vx / WF_DT; v->vel[1] = b.vy / WF_DT; v->vel[2] = b.vz / WF_DT;
    v->pitch = b.pitch; v->roll = b.roll; v->landed = b.grounded;
    v->throttle = fabsf(fwd);
}

/* A plane flies along its nose. The nose chases where the pilot looks; slow wings answer badly, and below the stall the nose
 * drops whatever he wants. On the ground it is a fast tricycle until there is air enough to lift it. */
static void fly_plane(WfSim *s, int i, WfVehicle *v, const SpCmd *c, int manned) {
    const float top = (float)wf_vehicle_speed_cms(WF_PLANE) * 0.01f, push = (float)wf_vehicle_accel_cmss(WF_PLANE) * 0.01f;
    const float stall = (float)wf_plane_stall_cms() * 0.01f, lift = (float)wf_plane_lift_cms() * 0.01f;
    float d[3], look_yaw = c->aim_x * 180.0f, look_pitch = c->aim_y * 90.0f;
    float speed = sqrtf(v->vel[0] * v->vel[0] + v->vel[1] * v->vel[1] + v->vel[2] * v->vel[2]);
    if (manned) v->throttle = wf_toward(v->throttle, c->fwd > 0.1f ? 1.0f : (c->fwd < -0.1f ? 0.0f : (v->landed ? 0.0f : v->throttle)), 0.9f * WF_DT);
    else v->throttle = wf_toward(v->throttle, 0.0f, 0.5f * WF_DT);
    float thrust = push * v->throttle, drag = push * (speed / top) * (speed / top);
    float ground = wf_stand(v->pos[0], v->pos[2], v->pos[1] - 1.5f, 0.5f) + wf_vehicle_base(WF_PLANE);

    if (v->landed) {
        speed += (thrust - drag * 0.5f - (c->fwd < -0.1f || !manned ? 9.0f : 0.6f)) * WF_DT;
        if (speed < 0.0f) speed = 0.0f;
        float turn = wf_wrap(look_yaw - v->yaw);
        if (manned && speed > 1.0f) v->yaw = wf_wrap(v->yaw + wf_toward(0.0f, turn, (speed > 20.0f ? 14.0f : 40.0f) * WF_DT));
        v->pitch = wf_toward(v->pitch, 0.0f, 30.0f * WF_DT);
        v->roll = wf_toward(v->roll, 0.0f, 60.0f * WF_DT);
        wf_dir(v->yaw, 0.0f, d);
        for (int k = 0; k < 3; k++) v->vel[k] = d[k] * speed;
        v->pos[0] += v->vel[0] * WF_DT; v->pos[2] += v->vel[2] * WF_DT;
        float next = wf_ground(v->pos[0], v->pos[2]) + wf_vehicle_base(WF_PLANE);
        if (speed > lift && manned && look_pitch > 1.0f) { v->landed = 0; v->pitch = 3.0f; v->pos[1] += 0.1f; }
        else if (v->pos[1] - next > 1.0f) v->landed = 0;
        else v->pos[1] = next;
        float x = v->pos[0], z = v->pos[2];
        if (wf_push(&x, &z, v->pos[1] - 1.5f, 0.3f, 2.5f, 1.8f)) {
            if (speed > 12.0f) { wf_wreck(s, i, v->last_by, WF_CRASH); return; }
            v->pos[0] = x; v->pos[2] = z;
        }
        return;
    }
    float bite = (speed - stall * 0.6f) / (stall * 0.9f);
    bite = bite < 0.1f ? 0.1f : (bite > 1.0f ? 1.0f : bite);
    float turn = wf_wrap(look_yaw - v->yaw), rate = (float)wf_vehicle_turn_degs(WF_PLANE) * bite;
    if (!manned) { turn = 0.0f; look_pitch = -35.0f; }
    /* bank into the turn; the more bank, the more the wings pull the nose round */
    float want_roll = -turn * 2.2f;              /* turning left puts the left wing down */
    want_roll = want_roll > 75.0f ? 75.0f : (want_roll < -75.0f ? -75.0f : want_roll);
    v->roll = wf_toward(v->roll, want_roll, 170.0f * WF_DT);
    float pull = fabsf(v->roll) / 75.0f;
    float yaw_step = rate * (0.15f + 0.85f * pull) * WF_DT;
    if (turn * v->roll > 0.0f) yaw_step *= 0.1f;
    v->yaw = wf_wrap(v->yaw + wf_toward(0.0f, turn * 0.08f, yaw_step));
    if (speed < stall) look_pitch = fminf(look_pitch, -25.0f);
    if (v->pos[1] > (float)wf_sky()) look_pitch = fminf(look_pitch, -8.0f);
    v->pitch += wf_toward(0.0f, (look_pitch - v->pitch) * 0.08f, (float)wf_plane_climb_degs() * bite * WF_DT);
    wf_dir(v->yaw, v->pitch, d);
    speed += (thrust - drag - G * 1.15f * d[1]) * WF_DT;
    if (speed < 8.0f) speed = 8.0f;
    for (int k = 0; k < 3; k++) v->vel[k] = d[k] * speed;
    if (speed < stall) v->vel[1] -= (stall - speed) * 0.5f;
    const float was[3] = { v->pos[0], v->pos[1], v->pos[2] };
    for (int k = 0; k < 3; k++) v->pos[k] += v->vel[k] * WF_DT;
    if (v->pos[1] <= ground) {
        float sink = -v->vel[1], slope = wf_ground(v->pos[0] + d[0] * 6.0f, v->pos[2] + d[2] * 6.0f) - wf_ground(v->pos[0], v->pos[2]);
        if (sink < (float)wf_plane_crash_cms() * 0.01f && v->pitch > -14.0f && fabsf(v->roll) < 35.0f && fabsf(slope) < 1.3f) {
            v->landed = 1; v->pos[1] = ground; v->vel[1] = 0.0f;
        } else { wf_wreck(s, i, v->last_by, WF_CRASH); return; }
    }
    float travel = speed * WF_DT;
    if (travel > 0.001f && wf_ray(was, d, travel + 2.0f) < travel + 1.5f && !v->landed && v->pos[1] > ground + 0.5f) wf_wreck(s, i, v->last_by, WF_CRASH);
}

static void fly_heli(WfSim *s, int i, WfVehicle *v, const SpCmd *c, int manned) {
    const float top = (float)wf_vehicle_speed_cms(WF_HELI) * 0.01f, side = (float)wf_heli_strafe_cms() * 0.01f, climb = (float)wf_heli_climb_cms() * 0.01f;
    const float pull = (float)wf_vehicle_accel_cmss(WF_HELI) * 0.01f;
    v->spool = wf_toward(v->spool, manned ? 1.0f : 0.0f, WF_DT / (manned ? 2.2f : 5.0f));
    v->throttle = v->spool;
    float ground = wf_stand(v->pos[0], v->pos[2], v->pos[1] - 1.7f, 0.5f) + wf_vehicle_base(WF_HELI), up = 0.0f;
    if (c->buttons & WF_JUMP) up = 1.0f;
    if (c->buttons & WF_DOWN) up = -0.8f;
    if (v->pos[1] > (float)wf_sky() * 0.75f && up > 0.0f) up = 0.0f;
    if (v->landed) {
        v->vel[0] = v->vel[1] = v->vel[2] = 0.0f;
        v->pitch = wf_toward(v->pitch, 0.0f, 20.0f * WF_DT);
        v->roll = wf_toward(v->roll, 0.0f, 20.0f * WF_DT);
        v->pos[1] = ground;
        if (v->spool > 0.95f && up > 0.0f) { v->landed = 0; v->pos[1] += 0.1f; }
        return;
    }
    if (manned) v->yaw = wf_turn(v->yaw, c->aim_x * 180.0f, (float)wf_vehicle_turn_degs(WF_HELI) * WF_DT);
    float f[3], r[3];
    wf_dir(v->yaw, 0.0f, f);
    wf_dir(v->yaw - 90.0f, 0.0f, r);
    float fwd = manned ? c->fwd * (c->fwd < 0.0f ? 0.5f : 1.0f) * top : 0.0f, str = manned ? c->str * side : 0.0f;
    float ax = f[0] * fwd + r[0] * str - v->vel[0], az = f[2] * fwd + r[2] * str - v->vel[2], a = sqrtf(ax * ax + az * az), k = a > 0.001f ? fminf(pull * WF_DT, a) / a : 0.0f;
    v->vel[0] += ax * k; v->vel[2] += az * k;
    v->vel[1] = wf_toward(v->vel[1], v->spool < 0.6f ? -14.0f : up * climb, (v->spool < 0.6f ? G : 14.0f) * WF_DT);
    /* it leans the way it is being pushed */
    float along = v->vel[0] * f[0] + v->vel[2] * f[2], across = v->vel[0] * r[0] + v->vel[2] * r[2];
    v->pitch = wf_toward(v->pitch, -along / top * 12.0f - (fwd - along) * 0.35f, 45.0f * WF_DT);
    v->roll = wf_toward(v->roll, across / side * 14.0f + (str - across) * 0.5f, 60.0f * WF_DT);
    for (int j = 0; j < 3; j++) v->pos[j] += v->vel[j] * WF_DT;
    float x = v->pos[0], z = v->pos[2], flat = sqrtf(v->vel[0] * v->vel[0] + v->vel[2] * v->vel[2]);
    if (wf_push(&x, &z, v->pos[1] - 1.6f, 0.2f, 3.2f, 2.2f)) {
        v->pos[0] = x; v->pos[2] = z;
        if (flat > 5.0f) wf_hurt_vehicle(s, i, flat * flat * 0.5f, v->last_by, WF_CRASH);
        v->vel[0] *= -0.3f; v->vel[2] *= -0.3f;
        if (!v->live) return;
    }
    if (v->pos[1] <= ground) {
        v->pos[1] = ground;
        if (-v->vel[1] > (float)wf_heli_crash_cms() * 0.01f || flat > 16.0f) { wf_wreck(s, i, v->last_by, WF_CRASH); return; }
        if (up <= 0.0f || v->spool < 0.6f) v->landed = 1;
        v->vel[1] = 0.0f;
    }
}

void wf_vehicle_tick(WfSim *s, int i) {
    static const SpCmd none = { 0, 0, 0, 0, 0 };
    WfVehicle *v = &s->car[i];
    const WfSoldier *m = v->crew[0] ? &s->man[v->crew[0]] : NULL;
    SpCmd c = m ? m->cmd : none;
    if (!m) { c.aim_x = v->yaw / 180.0f; }
    if (v->kind <= WF_TANK) drive(s, v, &c);
    else if (v->kind == WF_PLANE) fly_plane(s, i, v, &c, m != NULL);
    else fly_heli(s, i, v, &c, m != NULL);
    if (!v->live) return;
    if (v->kind == WF_TANK && m) {
        float step = (float)wf_turret_degs() * WF_DT, want = c.aim_y * 90.0f;
        v->aim_yaw = wf_turn(v->aim_yaw, c.aim_x * 180.0f, step);
        v->aim_pitch = wf_toward(v->aim_pitch, want > 22.0f ? 22.0f : (want < -10.0f ? -10.0f : want), step);
    }
}
void wf_vehicle_muzzle(const WfVehicle *v, int seat, int alt, float p[3], float *yaw, float *pitch) {
    float d[3];
    for (int k = 0; k < 3; k++) p[k] = v->pos[k];
    if (v->kind == WF_TANK && seat == 0) {
        *yaw = v->aim_yaw; *pitch = v->aim_pitch;
        wf_dir(*yaw, *pitch, d);
        p[1] += 0.95f;
        for (int k = 0; k < 3; k++) p[k] += d[k] * 4.0f;
    } else if (v->kind == WF_PLANE) {
        *yaw = v->yaw; *pitch = alt ? -90.0f : v->pitch;
        wf_dir(v->yaw, v->pitch, d);
        for (int k = 0; k < 3; k++) p[k] += d[k] * (alt ? 0.0f : 3.5f);
        p[1] -= alt ? 1.6f : 0.0f;
    } else if (v->kind == WF_HELI && seat == 0) {
        *yaw = v->yaw;
        *pitch = fmaxf(-40.0f, fminf(18.0f, *pitch));
        wf_dir(*yaw, *pitch, d);
        for (int k = 0; k < 3; k++) p[k] += d[k] * 3.0f;
        p[1] -= 0.6f;
    } else {                                     /* a gunner standing in the back: his own aim, from his own eyes */
        p[1] += v->kind == WF_HELI ? -0.4f : 1.5f;
    }
}
