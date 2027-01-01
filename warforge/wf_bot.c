/* wf_bot.c -- a player made of code. It connects like anyone, is told what anyone is told (wf_wire.h), remembers it, and sends
 * back two sticks and some buttons. Before it may shoot at something it has to have a clear line to it, notice it, turn to it,
 * and then it misses by as much as its seat says it should. How sharp, and who would rather fly, is wf_rules.prn. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "wf_bot.h"
#include "wf_wire.h"
#include "rules/rules.h"

#define DEG 57.29578f
enum { NOBODY = 0, MAN, CAR };

typedef struct {
    int seat, role;
    uint32_t rng, now, plan_ms, epoch_ms;
    WfSeen see;
    WfEventNews news[WF_NEWS_EVENTS];
    float at[3], vel[3];                         /* where I am */
    float yaw, pitch;                            /* where I look */
    int goal;                                    /* a flag */
    float spot[2];                               /* and where round it */
    uint32_t spot_ms;
    int target, target_id;
    uint32_t noticed_ms, burst_ms, err_ms;
    float err[2];
    int want_car;                                /* a machine to walk to, -1 */
    uint32_t car_ms, use_ms, deploy_ms;
    float swerve;                                /* degrees off the straight way, round something */
    uint32_t swerve_ms, moved_ms, back_ms, away_ms;
    float moved_at[2];
    int was_alive, hop, bombing;
} Bot;

static float rnd(Bot *b) { b->rng = b->rng * 1664525u + 1013904223u; return (float)((b->rng >> 8) & 0xffffu) / 65536.0f; }
static float flat(float x, float z) { return sqrtf(x * x + z * z); }
static float yaw_to(float dx, float dz) { return atan2f(-dx, -dz) * DEG; }
static int past(const Bot *b, uint32_t t) { return (int32_t)(b->now - t) >= 0; }

static void *bot_create(int seat) {
    Bot *b = (Bot *)calloc(1, sizeof *b);
    if (!b) return NULL;
    wf_map();
    b->seat = seat;
    b->role = wf_bot_role(seat);
    b->rng = 7919u * (uint32_t)seat + 17u;
    b->want_car = -1;
    return b;
}
static void bot_destroy(void *b) { free(b); }
static void bot_snapshot(void *p, int me, const uint8_t *buf, int len) { Bot *b = (Bot *)p; wf_seen_take(&b->see, me, buf, len, b->now, b->news); }

/* ---- what to do ---- */
static void pick_goal(Bot *b) {
    const WfNews *n = &b->see.now;
    float best = 1e9f;
    uint32_t epoch = (b->now + (uint32_t)b->seat * 977u) / 40000u;
    for (int f = 0; f < WF_FLAGS; f++) {
        float d = flat((float)wf_flag_x(f) - b->at[0], (float)wf_flag_z(f) - b->at[2]);
        int mine = n->flag[f].owner == n->me.team, full = abs(n->flag[f].way) > 92;
        uint32_t h = ((uint32_t)b->seat * 2654435761u) ^ (epoch * 40503u + (uint32_t)f * 9973u);
        float cost = d + (mine ? (full ? 750.0f : 120.0f) : 0.0f) + (float)((h >> 9) & 1023u) * 0.6f;
        if (f == b->goal) cost -= 60.0f;
        if (cost < best) { best = cost; b->goal = f; }
    }
}
static int can_hurt(int w, int kind) { return wf_weapon_vs_vehicle(w, kind) >= (kind == WF_TANK ? 80 : 4); }

static int sees(const Bot *b, const float eye[3], int kind, int id) {
    float to[3];
    memcpy(to, kind == MAN ? b->see.man[id].at.snap.pos : b->see.car[id].at.snap.pos, sizeof to);
    if (kind == MAN) to[1] += 1.2f; else to[1] += 0.6f;
    return wf_clear(eye, to);
}
static void pick_target(Bot *b, const float eye[3], int w, int w2, float range) {
    const WfNews *n = &b->see.now;
    struct { float d; int kind, id; } near[4];
    int got = 0;
    for (int pass = 0; pass < 2; pass++) for (int i = pass ? 0 : 1; i < (pass ? WF_PADS : WF_PLAYERS + 1); i++) {
        const SpTrack *t = pass ? &b->see.car[i].at : &b->see.man[i].at;
        if (!t->live || sp_since(b->now, pass ? b->see.car[i].told_ms : b->see.man[i].told_ms) > 1500) continue;
        float rate = 1.0f;
        if (pass) {
            const WfCarNews *c = &b->see.car[i].last;
            if ((!c->crew[0] && !c->crew[1]) || c->team == n->me.team) continue;
            if (!can_hurt(w, c->kind) && !(w2 >= 0 && can_hurt(w2, c->kind))) continue;
            rate = can_hurt(w, c->kind) && wf_weapon_vs_vehicle(w, c->kind) > 100 ? 0.45f : 0.8f;     /* the right tool: go for it */
        } else if (n->team[i] == n->me.team) continue;
        const float *p = t->snap.pos;
        float dx = p[0] - eye[0], dy = p[1] - eye[1], dz = p[2] - eye[2], d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d > range) continue;
        d *= rate;
        if (b->target == (pass ? CAR : MAN) && b->target_id == i) d *= 0.6f;
        int at = got < 4 ? got++ : 3;
        if (at == 3 && got == 4 && near[3].d <= d && near[3].kind) { continue; }
        while (at > 0 && near[at - 1].d > d) { near[at] = near[at - 1]; at--; }
        near[at].d = d; near[at].kind = pass ? CAR : MAN; near[at].id = i;
    }
    for (int k = 0; k < got && k < 3; k++) {
        if (!sees(b, eye, near[k].kind, near[k].id)) continue;
        if (b->target != near[k].kind || b->target_id != near[k].id) b->noticed_ms = b->now;
        b->target = near[k].kind; b->target_id = near[k].id;
        return;
    }
    b->target = NOBODY;
}
/* Where to look to hit the target with w from `from`. Returns the distance. */
static float aim_at(Bot *b, const float from[3], int w, const float ride_vel[3], float *yaw, float *pitch) {
    const SpTrack *t = b->target == CAR ? &b->see.car[b->target_id].at : &b->see.man[b->target_id].at;
    const SpPose p = sp_track_at(t, b->now);
    float to[3] = { p.pos[0], p.pos[1] + (b->target == MAN ? 1.1f : 0.2f), p.pos[2] }, d = 0.0f, fly = 0.0f;
    float speed = (float)wf_weapon_speed_cms(w) * 0.01f;
    for (int turn = 0; turn < 2; turn++) {
        float x = to[0] - from[0], y = to[1] - from[1], z = to[2] - from[2];
        d = sqrtf(x * x + y * y + z * z);
        if (speed < 1.0f) break;
        fly = d / speed;
        for (int k = 0; k < 3; k++) to[k] = p.pos[k] + (t->vel[k] * 1000.0f - (ride_vel ? ride_vel[k] : 0.0f)) * fly;
        to[1] += (b->target == MAN ? 0.4f : 0.2f) + 4.9f * (float)wf_weapon_drop_permille(w) * 0.001f * fly * fly;
    }
    if (past(b, b->err_ms)) {
        float e = (float)wf_bot_error_mrad(b->seat, (int)d) * (w == WF_WINGS ? 0.5f : 1.0f) * 0.0573f;
        b->err[0] = (rnd(b) + rnd(b) - 1.0f) * e * 1.6f; b->err[1] = (rnd(b) + rnd(b) - 1.0f) * e;
        b->err_ms = b->now + 250 + (uint32_t)(rnd(b) * 350.0f);
    }
    float x = to[0] - from[0], y = to[1] - from[1], z = to[2] - from[2];
    *yaw = yaw_to(x, z) + b->err[0];
    *pitch = atan2f(y, flat(x, z)) * DEG + b->err[1];
    return d;
}
static int trigger(Bot *b, int w, float off, float d) {                          /* noticed it, pointing at it, in this burst */
    if (sp_since(b->now, b->noticed_ms) < (uint32_t)wf_bot_reaction_ms(b->seat) || off > 2.0f + 60.0f / (d + 8.0f)) return 0;
    uint32_t on = (uint32_t)wf_bot_burst_ms(w), all = on + (uint32_t)wf_bot_rest_ms(w);
    return (b->now + (uint32_t)b->seat * 131u) % all < on;
}
static void look(Bot *b, float yaw, float pitch, float rate, float dt) { b->yaw = wf_turn(b->yaw, yaw, rate * dt); b->pitch = wf_toward(b->pitch, pitch, rate * dt); }
static void press(Bot *b, SpCmd *c, uint32_t bit) { if (past(b, b->use_ms)) { c->buttons |= bit; if (past(b, b->use_ms + 60)) b->use_ms = b->now + 500; } }

/* the way round: if something solid is close ahead on this heading, the smallest turn that clears it */
static float way_round(Bot *b, float heading, float height, float reach) {
    if (!past(b, b->swerve_ms)) return wf_wrap(heading + b->swerve);
    static const float tries[7] = { 0, 30, -30, 60, -60, 95, -95 };
    float from[3] = { b->at[0], b->at[1] + height, b->at[2] }, d[3];
    float side = b->swerve < 0.0f ? -1.0f : 1.0f;
    b->swerve = 0.0f;
    for (int i = 0; i < 7; i++) {
        wf_dir(heading + tries[i] * side, 4.0f, d);
        if (wf_ray(from, d, reach) >= reach) { b->swerve = tries[i] * side; break; }
    }
    b->swerve_ms = b->now + (b->swerve == 0.0f ? 220 : 650);
    return wf_wrap(heading + b->swerve);
}
static int stuck(Bot *b, float less_than, uint32_t ms) {
    if (!past(b, b->moved_ms)) return 0;
    int is = flat(b->at[0] - b->moved_at[0], b->at[2] - b->moved_at[1]) < less_than;
    b->moved_at[0] = b->at[0]; b->moved_at[1] = b->at[2];
    b->moved_ms = b->now + ms;
    return is;
}

/* ---- on foot ---- */
static void pick_car(Bot *b) {
    const WfNews *n = &b->see.now;
    float best = b->role >= 2 ? 330.0f : (b->role ? 190.0f : 60.0f), far = flat((float)wf_flag_x(b->goal) - b->at[0], (float)wf_flag_z(b->goal) - b->at[2]);
    b->want_car = -1;
    for (int i = 0; i < WF_PADS; i++) {
        const WfSeenCar *s = &b->see.car[i];
        const WfCarNews *c = &s->last;
        if (!s->at.live || (c->crew[0] && c->crew[1]) || ((c->crew[0] || c->crew[1]) && c->team != n->me.team)) continue;
        float d = flat(c->pos[0] - b->at[0], c->pos[2] - b->at[2]);
        if (c->crew[0]) { if (wf_vehicle_seats(c->kind) < 2 || d > 22.0f || b->role >= 2 || flat(c->vel[0], c->vel[2]) > 4.0f) continue; }
        else if (c->kind == WF_PLANE) { if (b->role != 2) continue; }
        else if (c->kind == WF_HELI) { if (b->role != 3) continue; }
        else if (c->kind == WF_TANK) { if (b->role != 1 && d > 30.0f) continue; }
        else if (far < 200.0f || b->role >= 2) continue;
        if (d < best) { best = d; b->want_car = i; }
    }
    b->car_ms = b->now + 15000;
}
static void on_foot(Bot *b, SpCmd *c, float dt) {
    const WfNews *n = &b->see.now;
    const WfMe *me = &n->me;
    int w0 = wf_kit_weapon(me->kit, 0), w1 = wf_kit_weapon(me->kit, 1);
    float eye[3] = { b->at[0], b->at[1] + WF_EYE, b->at[2] };
    if (past(b, b->plan_ms)) {
        b->plan_ms = b->now + 260 + (uint32_t)(rnd(b) * 120.0f);
        pick_goal(b);
        pick_target(b, eye, w0, w1 == WF_ROCKET && me->slot + me->mags + me->alt_mags + me->mag + me->alt_mag > 0 ? w1 : -1, (float)(w1 == WF_ROCKET ? wf_bot_range(w1) : wf_bot_range(w0)));
        if (b->want_car < 0 || past(b, b->car_ms) || !b->see.car[b->want_car].at.live) pick_car(b);
        else { const WfCarNews *v = &b->see.car[b->want_car].last; if ((v->crew[0] && (v->crew[1] || wf_vehicle_seats(v->kind) < 2)) || ((v->crew[0] || v->crew[1]) && v->team != me->team)) pick_car(b); }
    }
    /* where to */
    float gx = (float)wf_flag_x(b->goal), gz = (float)wf_flag_z(b->goal), to_goal = flat(gx - b->at[0], gz - b->at[2]);
    if (past(b, b->spot_ms)) { float a = rnd(b) * 6.2832f, r = 3.0f + rnd(b) * 15.0f; b->spot[0] = cosf(a) * r; b->spot[1] = sinf(a) * r; b->spot_ms = b->now + 4000 + (uint32_t)(rnd(b) * 5000.0f); }
    float tx = gx + b->spot[0], tz = gz + b->spot[1];
    int boarding = 0;
    if (b->want_car >= 0) {
        const SpPose v = sp_track_at(&b->see.car[b->want_car].at, b->now);
        tx = v.pos[0]; tz = v.pos[2];
        float d = flat(tx - b->at[0], tz - b->at[2]) - wf_vehicle_half(b->see.car[b->want_car].last.kind)[2];
        if (d < 2.2f) press(b, c, WF_USE);
        boarding = d < 30.0f;
    }
    float away = flat(tx - b->at[0], tz - b->at[2]), heading = yaw_to(tx - b->at[0], tz - b->at[2]);
    int moving = away > 2.5f;
    if (boarding && away < 9.0f) b->swerve = 0.0f; else if (moving) heading = way_round(b, heading, 0.8f, 3.2f);
    if (moving && stuck(b, 0.9f, 1300)) { b->swerve = rnd(b) < 0.5f ? 100.0f : -100.0f; b->swerve_ms = b->now + 800; b->hop = 1; }
    /* the fight */
    int slot = 0, w = w0;
    float d = 0.0f;
    if (b->target) {
        int kind = b->target == CAR ? b->see.car[b->target_id].last.kind : -1;
        if (w1 == WF_ROCKET && kind >= 0 && (me->slot ? me->mag + me->mags : me->alt_mag + me->alt_mags) > 0) slot = 1;
        w = slot ? w1 : w0;
        float yaw, pitch;
        d = aim_at(b, eye, w, NULL, &yaw, &pitch);
        if (w1 == WF_GRENADE && b->target == MAN && d > 12.0f && d < 26.0f && (b->now / 1800u + (uint32_t)b->seat) % 6u == 0 && (me->slot ? me->mag : me->alt_mag) > 0) {
            slot = 1; w = w1;
            d = aim_at(b, eye, w, NULL, &yaw, &pitch);
        }
        look(b, yaw, pitch, 260.0f, dt);
        float off = fabsf(wf_wrap(b->yaw - yaw)) + fabsf(b->pitch - pitch);
        if (d <= (float)wf_bot_range(w) * 1.15f && me->slot == slot && trigger(b, w, off, d)) c->buttons |= WF_FIRE;
        if (d > 55.0f && w == w0) c->buttons |= WF_ALT;
        if (!boarding) {                         /* keep going for the ground, but not in a straight line */
            float weave = sinf((float)(b->now % 62832u) * 0.0021f + (float)b->seat);
            if (d < 35.0f || (d < 90.0f && to_goal < 60.0f)) { heading = wf_wrap(b->yaw + (weave > 0.0f ? 80.0f : -80.0f)); moving = fabsf(weave) > 0.25f; }
            else heading = wf_wrap(heading + weave * 25.0f);
        }
    } else {
        /* an engineer with nobody to shoot mends what is broken beside him */
        int mend = 0;
        if (w1 == WF_WRENCH) for (int i = 0; i < WF_PADS && !mend; i++) {
            const WfSeenCar *s = &b->see.car[i];
            if (!s->at.live || s->last.hp > 215 || (s->last.team != me->team && (s->last.crew[0] || s->last.crew[1]))) continue;
            float x = s->at.snap.pos[0] - b->at[0], z = s->at.snap.pos[2] - b->at[2], r = flat(x, z), reach = wf_vehicle_half(s->last.kind)[2] + 1.6f;
            if (r > 24.0f) continue;
            mend = 1;
            look(b, yaw_to(x, z), atan2f(s->at.snap.pos[1] - eye[1], r) * DEG, 300.0f, dt);
            heading = yaw_to(x, z); moving = r > reach; slot = 1;
            if (r < reach + 1.2f) c->buttons |= WF_FIRE;
        }
        if (!mend) { look(b, heading, 0.0f, 200.0f, dt); if (away > 14.0f) c->buttons |= WF_SPRINT; }
        if (!mend && me->slot == 0 && me->mag * 2 < wf_weapon_mag(w0)) press(b, c, WF_RELOAD);
    }
    if (slot) c->buttons |= WF_SLOT2;
    if (moving) { float off = wf_wrap(heading - b->yaw) / DEG; c->fwd = cosf(off); c->str = -sinf(off); }
    if (b->hop) { c->buttons |= WF_JUMP; b->hop = 0; }
}

/* ---- on wheels and tracks ---- */
static void drive(Bot *b, SpCmd *c, const SpPose *v, int kind, float dt) {
    const WfNews *n = &b->see.now;
    float gx = (float)wf_flag_x(b->goal) + b->spot[0], gz = (float)wf_flag_z(b->goal) + b->spot[1];
    float away = flat(gx - b->at[0], gz - b->at[2]), speed = flat(b->vel[0], b->vel[2]);
    float muzzle[3] = { b->at[0], b->at[1] + 1.0f, b->at[2] };
    if (past(b, b->plan_ms)) {
        b->plan_ms = b->now + 300;
        pick_goal(b);
        if (kind == WF_TANK) pick_target(b, muzzle, WF_CANNON, -1, (float)wf_bot_range(WF_CANNON));
    }
    if (kind == WF_JEEP && away < 42.0f) { if (speed < 3.5f) press(b, c, WF_USE); c->fwd = speed > 2.0f ? -1.0f : 0.0f; b->want_car = -1; b->car_ms = b->now + 15000; return; }
    float heading = way_round(b, yaw_to(gx - b->at[0], gz - b->at[2]), 0.9f, kind == WF_JEEP ? 20.0f : 13.0f), off = wf_wrap(heading - v->ang[0]);
    int mine = n->flag[b->goal].owner == n->me.team;
    if (away > (mine ? 30.0f : 9.0f)) { c->str = fmaxf(-1.0f, fminf(1.0f, -off / 22.0f)); c->fwd = fabsf(off) > 70.0f ? 0.25f : 1.0f; }
    if (kind == WF_TANK && b->target && b->target_id >= 0 && sp_since(b->now, b->noticed_ms) < 9000 && away > 60.0f && away < 400.0f) c->fwd *= 0.45f;     /* fight on the move, not flat out */
    if (c->fwd != 0.0f && past(b, b->back_ms) && stuck(b, 1.6f, 2200)) { b->back_ms = b->now + 1700; b->swerve = rnd(b) < 0.5f ? 60.0f : -60.0f; b->swerve_ms = b->now + 3200; }
    if (!past(b, b->back_ms)) { c->fwd = -1.0f; c->str = b->swerve > 0.0f ? 0.8f : -0.8f; }
    if (kind != WF_TANK) { look(b, v->ang[0], 0.0f, 120.0f, dt); return; }
    if (!b->target) { look(b, heading, 0.0f, 90.0f, dt); return; }
    float yaw, pitch, d = aim_at(b, muzzle, WF_CANNON, NULL, &yaw, &pitch);
    look(b, yaw, pitch, 200.0f, dt);
    const SpPose gun = sp_track_at(&b->see.car[n->me.ride].aim, b->now);
    if (trigger(b, WF_CANNON, fabsf(wf_wrap(gun.ang[0] - yaw)) + fabsf(gun.ang[1] - pitch), d)) c->buttons |= WF_FIRE;
}
static void gunner(Bot *b, SpCmd *c, float dt) {
    const WfNews *n = &b->see.now;
    const WfCarNews *v = &b->see.car[n->me.ride].last;
    float eye[3] = { b->at[0], b->at[1] + (v->kind == WF_HELI ? -0.4f : 1.5f), b->at[2] };
    if (past(b, b->plan_ms)) { b->plan_ms = b->now + 260; pick_target(b, eye, WF_MG, -1, (float)wf_bot_range(WF_MG)); pick_goal(b); }
    if (!v->crew[0] && sp_since(b->now, b->see.car[n->me.ride].told_ms) < 300) { if (v->kind == WF_HELI && !v->landed && b->role != 3) press(b, c, WF_USE); else press(b, c, WF_SEAT); }
    if (!b->target) { look(b, v->yaw, 0.0f, 120.0f, dt); return; }
    float yaw, pitch, d = aim_at(b, eye, WF_MG, NULL, &yaw, &pitch);
    look(b, yaw, pitch, 240.0f, dt);
    if (trigger(b, WF_MG, fabsf(wf_wrap(b->yaw - yaw)) + fabsf(b->pitch - pitch), d)) c->buttons |= WF_FIRE;
}

/* ---- in the air ---- */
static float higher(const Bot *b, float seconds) {                              /* the tallest ground under the next few seconds */
    float top = -50.0f;
    for (float t = 0.0f; t <= seconds; t += 0.4f) top = fmaxf(top, wf_ground(b->at[0] + b->vel[0] * t, b->at[2] + b->vel[2] * t));
    return top;
}
static void pilot(Bot *b, SpCmd *c, const SpPose *v, int landed, float dt) {
    const WfNews *n = &b->see.now;
    const WfMe *me = &n->me;
    float speed = sqrtf(b->vel[0] * b->vel[0] + b->vel[1] * b->vel[1] + b->vel[2] * b->vel[2]);
    c->fwd = 1.0f;
    if (landed) {
        float x0, x1, z, half;
        wf_runway(me->team, &x0, &x1, &z, &half);
        float head = me->team ? 90.0f : -90.0f;
        b->yaw = fabsf(b->at[2] - z) < half + 30.0f ? head : yaw_to(-b->at[0], -b->at[2]);
        b->pitch = speed > (float)wf_plane_lift_cms() * 0.0105f ? 14.0f : 0.0f;
        if (stuck(b, 1.0f, 9000) && speed < 1.0f) press(b, c, WF_USE);
        b->away_ms = b->now + 7000;
        return;
    }
    float over = b->at[1] - higher(b, 2.6f), here = b->at[1] - wf_ground(b->at[0], b->at[2]);
    if (past(b, b->plan_ms)) {
        b->plan_ms = b->now + 300;
        pick_goal(b);
        pick_target(b, b->at, WF_WINGS, WF_BOMB, 900.0f);
        b->bombing = b->target != NOBODY && me->alt_mag > 0 && (b->now / 30000u + (uint32_t)b->seat) % 2u && !(b->target == CAR && b->see.car[b->target_id].last.kind >= WF_PLANE && !b->see.car[b->target_id].last.landed);
    }
    float yaw = b->yaw, pitch = 0.0f;
    if (!past(b, b->away_ms)) {                  /* climbing out, for the next pass */
        yaw = v->ang[0] + (b->seat & 1 ? 12.0f : -12.0f);
        pitch = here > 150.0f ? 2.0f : 22.0f;
    } else if (b->target) {
        float d = aim_at(b, b->at, WF_WINGS, NULL, &yaw, &pitch);
        const float *to = b->target == CAR ? b->see.car[b->target_id].at.snap.pos : b->see.man[b->target_id].at.snap.pos;
        float off = fabsf(wf_wrap(v->ang[0] - yaw)), reach = flat(to[0] - b->at[0], to[2] - b->at[2]), drop = b->at[1] - to[1];
        if (b->bombing) {                        /* level over the top, and let go early */
            pitch = (95.0f - here) * 0.35f;
            pitch = pitch > 15.0f ? 15.0f : (pitch < -15.0f ? -15.0f : pitch);
            float fall = drop > 0.0f ? sqrtf(drop / 4.9f) : 0.0f, carry = flat(b->vel[0], b->vel[2]) * fall;
            if (off < 9.0f && fabsf(reach - carry) < 14.0f) c->buttons |= WF_ALT;
            if (reach < 25.0f || (reach < 200.0f && off > 70.0f)) b->away_ms = b->now + 4200;
        } else {
            if (trigger(b, WF_WINGS, (off + fabsf(v->ang[1] - pitch)) * 0.4f, d) && d < 620.0f) c->buttons |= WF_FIRE;
            if (d < 95.0f || (d < 260.0f && off > 60.0f)) b->away_ms = b->now + 3800;
        }
    } else {
        yaw = yaw_to((float)wf_flag_x(b->goal) - b->at[0], (float)wf_flag_z(b->goal) - b->at[2]);
        if (flat((float)wf_flag_x(b->goal) - b->at[0], (float)wf_flag_z(b->goal) - b->at[2]) < 90.0f) b->away_ms = b->now + 5000;
        pitch = (130.0f - here) * 0.25f;
        pitch = pitch > 20.0f ? 20.0f : (pitch < -15.0f ? -15.0f : pitch);
    }
    float edge = (float)wf_field_half() + 40.0f;
    if (fabsf(b->at[0]) > edge || fabsf(b->at[2]) > edge) { yaw = yaw_to(-b->at[0], -b->at[2]); pitch = fmaxf(pitch, 3.0f); }
    float room = b->target && !b->bombing ? 21.0f : 36.0f;
    if (over < room || (b->vel[1] < 0.0f && here + b->vel[1] * (room * 0.055f) < room)) { pitch = 32.0f; if (here < 60.0f) b->away_ms = b->now + 1800; }
    if (speed < 42.0f && here > 50.0f) pitch = fminf(pitch, 0.0f);
    look(b, yaw, pitch, 400.0f, dt);
    if (me->ride >= 0 && b->see.car[me->ride].last.hp < 40 && here > 45.0f && b->seat % 3) press(b, c, WF_USE);       /* over the side */
}
static void chopper(Bot *b, SpCmd *c, const SpPose *v, int landed, float dt) {
    const WfNews *n = &b->see.now;
    (void)v;
    float gx = (float)wf_flag_x(b->goal), gz = (float)wf_flag_z(b->goal), reach = flat(gx - b->at[0], gz - b->at[2]);
    if (past(b, b->plan_ms)) { b->plan_ms = b->now + 300; pick_goal(b); pick_target(b, b->at, WF_POD, -1, (float)wf_bot_range(WF_POD) * 1.4f); }
    float cruise = 46.0f + (float)(b->seat % 5) * 4.0f, over = b->at[1] - higher(b, 3.0f), rise = cruise - over - b->vel[1] * 1.1f;
    if (landed || rise > 3.0f) c->buttons |= WF_JUMP; else if (rise < -5.0f) c->buttons |= WF_DOWN;
    if (landed) { b->yaw = n->me.team ? 90.0f : -90.0f; return; }
    float yaw = yaw_to(gx - b->at[0], gz - b->at[2]), pitch = -8.0f;
    c->fwd = reach > 130.0f ? 1.0f : (reach < 80.0f ? -0.5f : 0.1f);
    c->str = reach < 200.0f ? (b->seat & 1 ? 0.55f : -0.55f) : 0.0f;
    if (b->target) {
        float d = aim_at(b, b->at, WF_POD, NULL, &yaw, &pitch);
        c->fwd = d > 190.0f ? 0.8f : (d < 90.0f ? -0.6f : 0.0f);
        c->str = b->seat & 1 ? 0.4f : -0.4f;
        look(b, yaw, pitch, 110.0f, dt);
        if (trigger(b, WF_POD, fabsf(wf_wrap(v->ang[0] - yaw)) * 0.8f, d) && pitch > -38.0f) c->buttons |= WF_FIRE;
    } else look(b, yaw, pitch, 90.0f, dt);
    float edge = (float)wf_field_half();
    if (fabsf(b->at[0]) > edge || fabsf(b->at[2]) > edge) { b->yaw = yaw_to(-b->at[0], -b->at[2]); c->fwd = 1.0f; c->str = 0.0f; }
    if (n->me.ride >= 0 && b->see.car[n->me.ride].last.hp < 45 && over > 25.0f) press(b, c, WF_USE);
}

/* ---- not there yet ---- */
static void deploy(Bot *b, SpCmd *c) {
    const WfNews *n = &b->see.now;
    int at = WF_HOME;
    if (b->was_alive || !b->deploy_ms) { b->deploy_ms = b->now + 200 + (uint32_t)(rnd(b) * 2500.0f); b->role = wf_bot_role(b->seat); }
    if (n->me.respawn_ms > 0 || !past(b, b->deploy_ms)) return;
    int ride_home = 0;
    for (int i = n->me.team * 12; b->role && i < n->me.team * 12 + 12; i++) {
        const WfSeenCar *s = &b->see.car[i];
        int k = s->last.kind;
        if (s->at.live && !s->last.crew[0] && flat(s->last.pos[0] - (float)wf_base_x(n->me.team), s->last.pos[2]) < 260.0f && (b->role == 1 ? k <= WF_TANK : k == b->role)) ride_home = 1;
    }
    if (!ride_home && b->role >= 2) b->role = 0;
    if (!ride_home && rnd(b) > 0.12f) {          /* the flag we hold that is nearest to one we do not */
        float best = 1e9f;
        for (int f = 0; f < WF_FLAGS; f++) {
            if (n->flag[f].owner != n->me.team) continue;
            float d = rnd(b) * 380.0f;
            float near = 2000.0f;
            for (int g = 0; g < WF_FLAGS; g++) if (n->flag[g].owner != n->me.team || n->flag[g].way * (n->me.team ? 1 : -1) < 90) near = fminf(near, flat((float)(wf_flag_x(f) - wf_flag_x(g)), (float)(wf_flag_z(f) - wf_flag_z(g))));
            if (d + near < best) { best = d + near; at = f; }
        }
    }
    c->buttons = WF_USE | (uint32_t)wf_bot_kit(b->seat + (int)(rnd(b) * 3.0f)) << WF_KIT_SHIFT | (uint32_t)at << WF_SPAWN_SHIFT;
}
static void bot_think(void *p, uint32_t now, SpCmd *c) {
    Bot *b = (Bot *)p;
    float dt = (float)sp_since(now, b->now) * 0.001f;
    b->now = now;
    if (!b->see.have) return;
    if (dt > 0.1f) dt = 0.1f;
    const WfMe *me = &b->see.now.me;
    if (!me->alive) { deploy(b, c); b->was_alive = 0; b->want_car = -1; b->target = NOBODY; return; }
    const SpPose self = sp_track_at(&b->see.self, now);
    for (int k = 0; k < 3; k++) { b->at[k] = self.pos[k]; b->vel[k] = me->vel[k]; }
    if (!b->was_alive) { b->yaw = yaw_to(-b->at[0], -b->at[2]); b->pitch = 0.0f; b->plan_ms = b->spot_ms = now; b->moved_ms = now + 2500; b->back_ms = now; b->use_ms = now; b->car_ms = now; b->swerve_ms = now; b->away_ms = now; }
    b->was_alive = 1;
    if (me->ride < 0) on_foot(b, c, dt);
    else {
        const WfSeenCar *s = &b->see.car[me->ride];
        const SpPose v = sp_track_at(&s->at, now);
        if (!s->at.live) return;
        if (me->seat) gunner(b, c, dt);
        else if (s->last.kind <= WF_TANK) drive(b, c, &v, s->last.kind, dt);
        else if (s->last.kind == WF_PLANE) pilot(b, c, &v, s->last.landed, dt);
        else chopper(b, c, &v, s->last.landed, dt);
    }
    c->aim_x = wf_wrap(b->yaw) / 180.0f;
    c->aim_y = b->pitch / 90.0f;
}
const SpBot WF_BOT = { bot_create, bot_destroy, bot_snapshot, bot_think };
