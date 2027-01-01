/* wf_view.c -- eyes, hands and ears: the look is the player's own and instant; everything else is what the packets said. */
#include "wf_view.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/sp_audio.h"
#include "rules/rules.h"

const char *wf_name(int id) {
    static const char *const w[40] = { "BADGER", "RAVEN", "COBALT", "MAPLE", "GRIZZLY", "TINKER", "FALCON", "MOOSE", "PEPPER", "ROCKET", "WALNUT", "VIPER", "BISCUIT", "HAMMER",
        "OTTER", "CINDER", "TURNIP", "LYNX", "GRAVEL", "DINGO", "PICKLE", "SABLE", "TROUT", "WRENCH", "HORNET", "MUSTARD", "YETI", "ACORN", "BANJO", "COMET", "DIESEL", "EMBER",
        "FERRET", "GUMBO", "HAVOC", "IGLOO", "JACKAL", "KETTLE", "LANTERN", "NIMBUS" };
    static char b[4][20];
    static int at;
    char *s = b[at = (at + 1) % 4];
    snprintf(s, sizeof b[0], "%s %d", w[(id * 7) % 40], id);
    return s;
}
const char *wf_weapon_name(int w) {
    static const char *const n[14] = { "RIFLE", "CARBINE", "SMG", "SNIPER", "GRENADE", "ROCKET", "WRENCH", "CANNON", "MACHINE GUN", "WING GUNS", "BOMB", "ROCKET POD", "CRASH", "LOST" };
    return w >= 0 && w < 14 ? n[w] : "";
}
SpPose wf_car_pose(const WfView *v, int slot, uint32_t now) { return sp_track_at(&v->see.car[slot].at, now); }

static void *view_create(void) {
    WfView *v = (WfView *)calloc(1, sizeof *v);
    if (!v) return NULL;
    v->bots = wf_menu_bots_default();
    for (int i = 0; i < WF_MOTORS; i++) v->snd.motor[i].rng = 99u + (unsigned)i;
    wf_paint_load();
    return v;
}
static void view_destroy(void *p) { wf_paint_free(); free(p); }
static void view_session(void *p, int on) {
    WfView *v = (WfView *)p;
    int bots = v->bots;
    SpMenu menu = v->menu;
    sp_audio_lock();
    memset(v, 0, sizeof *v);
    for (int i = 0; i < WF_MOTORS; i++) v->snd.motor[i].rng = 99u + (unsigned)i;
    sp_audio_unlock();
    v->bots = bots; v->menu = menu;
    v->in_session = on;
    v->spawn = WF_HOME;
    v->last_ride = -1;
}

/* ---- effects ---- */
static float rnd(void) { static uint32_t s = 12345u; s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xffffu) / 65536.0f; }
static void puff(WfView *v, const float p[3], float scatter, float speed, float size, float grow, float life, float fall, SpColor c, int glow) {
    WfPuff *q = &v->puff[v->next_puff];
    v->next_puff = (v->next_puff + 1) % WF_PUFFS;
    for (int k = 0; k < 3; k++) { q->p[k] = p[k] + (rnd() - 0.5f) * scatter; q->v[k] = (rnd() - 0.5f) * speed * 2.0f; }
    if (q->v[1] < 0.0f) q->v[1] *= -0.6f;
    q->size = size * (0.7f + rnd() * 0.6f); q->grow = grow; q->life = life * (0.7f + rnd() * 0.6f); q->age = 0.0f; q->fall = fall; q->c = c; q->glow = glow;
}
static void hear(const WfView *v, const float p[3], float *d, float *pan) {
    float x = p[0] - v->at[0], y = p[1] - v->at[1], z = p[2] - v->at[2];
    *d = sqrtf(x * x + y * y + z * z);
    *pan = *d < 1.0f ? 0.0f : (x * cosf(v->yaw * 0.01745f) - z * sinf(v->yaw * 0.01745f)) / *d * 0.75f;
}
static void gun_sound(WfView *v, int w, const float p[3], int own) {
    float d, pan;
    hear(v, p, &d, &pan);
    if (own) { d = 0.0f; pan = 0.0f; }
    float far = 1.0f / (1.0f + d * d / 1800.0f), low = fmaxf(0.10f, 0.75f - d * 0.0022f), wait = d / 340.0f, g = (own ? 0.34f : 0.42f) * far;
    switch (w) {
    case WF_SNIPER: wf_bang(&v->snd, g * 1.5f, pan, 1.0f, 0.5f, 150, -260, 0.16f, low, wait); break;
    case WF_ROCKET: case WF_POD: wf_bang(&v->snd, g * 1.3f, pan, 1.0f, 0.1f, 300, 500, 0.35f, 0.35f, wait); break;
    case WF_CANNON: wf_bang(&v->snd, g * 2.6f, pan, 1.0f, 1.0f, 95, -120, 0.30f, low * 0.5f, wait); break;
    case WF_GRENADE: wf_bang(&v->snd, g * 0.3f, pan, 0.6f, 0.0f, 0, 0, 0.05f, 0.4f, wait); break;
    case WF_BOMB: wf_bang(&v->snd, g * 0.5f, pan, 0.2f, 0.6f, 900, -380, 0.9f, 0.5f, wait); break;
    case WF_MG: case WF_WINGS: wf_bang(&v->snd, g * 1.05f, pan, 1.0f, 0.6f, 120, -400, 0.06f, low * 0.8f, wait); break;
    default: wf_bang(&v->snd, g * 0.9f, pan, 1.0f, 0.45f, w == WF_SMG ? 210.0f : 165.0f, -500, 0.055f, low, wait); break;
    }
}
static void boom(WfView *v, const float p[3], float big, uint32_t now) {
    float d, pan, far;
    hear(v, p, &d, &pan);
    far = 1.0f / (1.0f + d * d / (9000.0f * big));
    wf_bang(&v->snd, 0.95f * far * fminf(big, 1.6f), pan, 1.0f, 1.0f, 70, -45, 0.28f * big, fmaxf(0.06f, 0.32f - d * 0.0008f), d / 340.0f);
    for (int i = 0; i < (int)(9 * big); i++) puff(v, p, 2.0f * big, 7.0f * big, 2.2f * big, 7.0f * big, 0.30f, 0, sp_rgba(1.0f, 0.55f + rnd() * 0.3f, 0.18f, 0.9f), 1);
    for (int i = 0; i < (int)(10 * big); i++) puff(v, p, 2.5f * big, 3.5f * big, 2.0f * big, 3.2f, 1.9f, -1.0f, sp_rgba(0.26f, 0.24f, 0.22f, 0.55f), 0);
    for (int i = 0; i < (int)(8 * big); i++) puff(v, p, 1.0f, 15.0f * big, 0.35f, 0.0f, 0.9f, 18.0f, sp_rgba(0.34f, 0.27f, 0.19f, 1.0f), 0);
    if (d < 60.0f * big) v->shake = fmaxf(v->shake, (1.0f - d / (60.0f * big)) * 1.3f * big);
    for (int i = 0; i < WF_FLYING; i++) if (v->flying[i].on) { float x = v->flying[i].p[0] - p[0], y = v->flying[i].p[1] - p[1], z = v->flying[i].p[2] - p[2]; if (x * x + y * y + z * z < 30.0f * 30.0f && sp_since(now, v->flying[i].born) > 40) { v->flying[i].on = 0; break; } }
}
static void happen(WfView *v, const WfEventNews *e, uint32_t now) {
    switch (e->type) {
    case WF_EV_SHOT: {
        WfTracer *t = &v->tracer[v->next_tracer];
        v->next_tracer = (v->next_tracer + 1) % WF_TRACERS;
        memcpy(t->a, e->p, sizeof t->a); memcpy(t->b, e->q, sizeof t->b);
        t->ms = now; t->w = e->w;
        if (e->a == v->see.me && v->first_person) { float d[3], r[3]; wf_dir(v->yaw, v->pitch, d); wf_dir(v->yaw - 90.0f, 0, r); for (int k = 0; k < 3; k++) t->a[k] = v->at[k] + d[k] * 1.2f + r[k] * 0.2f * (1.0f - v->zoom) - (k == 1 ? 0.15f : 0.0f); }
        puff(v, e->q, 0.1f, 1.2f, e->b ? 0.25f : 0.4f, 1.6f, 0.35f, 0, e->b ? sp_rgba(0.75f, 0.2f, 0.15f, 0.8f) : sp_rgba(0.6f, 0.53f, 0.42f, 0.7f), 0);
        gun_sound(v, e->w, e->p, e->a == v->see.me);
        break;
    }
    case WF_EV_LAUNCH:
        for (int i = 0; i < WF_FLYING; i++) if (!v->flying[i].on) { WfFlying *f = &v->flying[i]; f->on = 1; f->w = e->w; f->born = now; memcpy(f->p, e->p, sizeof f->p); memcpy(f->v, e->q, sizeof f->v); break; }
        if (e->w == WF_CANNON) for (int i = 0; i < 5; i++) puff(v, e->p, 0.6f, 3.0f, 1.2f, 5.0f, 0.25f, 0, sp_rgba(1, 0.75f, 0.35f, 0.9f), 1);
        gun_sound(v, e->w, e->p, e->a == v->see.me);
        break;
    case WF_EV_BOOM: boom(v, e->p, e->w == WF_CRASH ? 1.9f : (e->w == WF_BOMB ? 2.6f : (e->w == WF_GRENADE ? 0.8f : 1.0f)), now); break;
    case WF_EV_KILL:
        memmove(&v->feed[1], &v->feed[0], sizeof v->feed[0] * (WF_FEED - 1));
        v->feed[0].a = e->a; v->feed[0].b = e->b; v->feed[0].w = e->w; v->feed[0].ms = now;
        if (e->a == v->see.me) v->kill_ms = now;
        break;
    case WF_EV_HIT: v->hit_ms = now; v->hit_kill = e->a; wf_bang(&v->snd, e->a ? 0.3f : 0.16f, 0, 0, 1, e->a ? 1500.0f : 1050.0f, e->a ? -2500.0f : 0.0f, 0.04f, 1, 0); break;
    case WF_EV_HURT: v->hurt_ms = now; v->hurt_from = atan2f(-(e->p[0] - v->at[0]), -(e->p[2] - v->at[2])) * 57.29578f; v->shake = fmaxf(v->shake, 0.25f); wf_bang(&v->snd, 0.3f, 0, 0.7f, 0.8f, 90, -60, 0.08f, 0.2f, 0); break;
    case WF_EV_FLAG: v->flag_ms = now; v->flag_id = e->a; v->flag_owner = e->b; if (e->b >= 0) { int ours = e->b == v->see.now.me.team; wf_bang(&v->snd, 0.22f, 0, 0, 1, ours ? 660.0f : 440.0f, 0, 0.14f, 1, 0); wf_bang(&v->snd, 0.22f, 0, 0, 1, ours ? 880.0f : 330.0f, 0, 0.3f, 1, 0.16f); } break;
    default: break;
    }
}
static void view_snapshot(void *p, int me, const uint8_t *buf, int len, uint32_t now) {
    WfView *v = (WfView *)p;
    WfEventNews fresh[WF_NEWS_EVENTS];
    int n = wf_seen_take(&v->see, me, buf, len, now, fresh);
    if (n < 0) return;
    const WfMe *m = &v->see.now.me;
    if (m->alive && !v->was_alive) { v->yaw = atan2f(v->see.now.me.pos[0], v->see.now.me.pos[2]) * 57.29578f; v->pitch = 0.0f; v->slot = 0; v->deploy = 0; v->alive_ms = now; }
    if (m->ride != v->last_ride && m->ride >= 0 && v->see.car[m->ride].at.live) { v->yaw = v->see.car[m->ride].last.yaw; v->pitch = 0.0f; v->cam_dist = 2.0f; }
    if (!m->alive && v->was_alive) v->deploy = 0;
    if (v->spawn < WF_FLAGS && v->see.now.flag[v->spawn].owner != m->team) v->spawn = WF_HOME;
    v->was_alive = m->alive;
    v->last_ride = m->ride;
    sp_audio_lock();
    for (int i = 0; i < n; i++) happen(v, &fresh[i], now);
    if (m->alive && m->mag < v->last_mag) v->kick = 1.0f;
    sp_audio_unlock();
    v->last_mag = m->mag;
}

/* ---- hands ---- */
static void next_spawn(WfView *v, int dir) {
    const WfNews *n = &v->see.now;
    for (int i = 0; i < 6; i++) {
        int k = v->spawn == WF_HOME ? 5 : v->spawn;
        k = (k + dir + 6) % 6;
        v->spawn = k == 5 ? WF_HOME : k;
        if (k == 5 || n->flag[k].owner == n->me.team) return;
    }
}
static void view_input(void *p, const SpInput *in, SpCmd *cmd) {
    WfView *v = (WfView *)p;
    const WfMe *me = &v->see.now.me;
    const uint8_t *k = in->down;
    v->scores = k[SP_KEY_TAB];
    if (in->hit['M']) v->big_map = !v->big_map;
    if (in->autopilot) { v->yaw = in->autopilot->aim_x * 180.0f; v->pitch = in->autopilot->aim_y * 90.0f; return; }
    cmd->buttons = (uint32_t)v->kit << WF_KIT_SHIFT | (uint32_t)v->spawn << WF_SPAWN_SHIFT;
    if (!me->alive) {
        for (int i = 0; i < 4; i++) if (in->hit['1' + i]) v->kit = i;
        if (in->hit['A'] || in->hit[SP_KEY_LEFT] || (in->pad_hit & SP_PAD_LEFT)) next_spawn(v, -1);
        if (in->hit['D'] || in->hit[SP_KEY_RIGHT] || (in->pad_hit & SP_PAD_RIGHT)) next_spawn(v, 1);
        if (in->hit['W'] || in->hit[SP_KEY_UP] || (in->pad_hit & SP_PAD_UP)) v->kit = (v->kit + 3) % 4;
        if (in->hit['S'] || in->hit[SP_KEY_DOWN] || (in->pad_hit & SP_PAD_DOWN)) v->kit = (v->kit + 1) % 4;
        if (in->hit[SP_KEY_SPACE] || in->hit[SP_KEY_ENTER] || in->hit['E'] || (in->mouse_hit & 1) || (in->pad_hit & SP_PAD_A)) v->deploy = 1;
        if (v->deploy) cmd->buttons |= WF_USE;
        return;
    }
    float fov = v->cam.fov_deg > 1.0f ? v->cam.fov_deg / 74.0f : 1.0f;
    v->yaw = wf_wrap(v->yaw - in->mouse_x * 0.10f * fov - (fabsf(in->rx) > 0.12f ? in->rx * fabsf(in->rx) * 3.2f * fov : 0.0f));
    v->pitch -= in->mouse_y * 0.10f * fov + (fabsf(in->ry) > 0.12f ? in->ry * fabsf(in->ry) * 2.2f * fov : 0.0f);
    v->pitch = v->pitch > 88.0f ? 88.0f : (v->pitch < -88.0f ? -88.0f : v->pitch);
    if (k['W'] || k[SP_KEY_UP]) cmd->fwd += 1.0f;
    if (k['S'] || k[SP_KEY_DOWN]) cmd->fwd -= 1.0f;
    if (k['D'] || k[SP_KEY_RIGHT]) cmd->str += 1.0f;
    if (k['A'] || k[SP_KEY_LEFT]) cmd->str -= 1.0f;
    if (fabsf(in->ly) > 0.15f) cmd->fwd -= in->ly;
    if (fabsf(in->lx) > 0.15f) cmd->str += in->lx;
    if (in->hit['1']) v->slot = 0;
    if (in->hit['2']) v->slot = 1;
    if (in->wheel || (in->pad_hit & SP_PAD_Y)) v->slot ^= 1;
    if ((in->mouse_down & 1) || in->rt > 0.4f) cmd->buttons |= WF_FIRE;
    if ((in->mouse_down & 2) || in->lt > 0.4f) cmd->buttons |= WF_ALT;
    if (k[SP_KEY_SPACE] || (in->pad_down & SP_PAD_A)) cmd->buttons |= WF_JUMP;
    if (k[SP_KEY_LSHIFT] || (in->pad_down & SP_PAD_LB)) cmd->buttons |= WF_SPRINT;
    if (k[SP_KEY_LCTRL] || k['C'] || (in->pad_down & SP_PAD_B)) cmd->buttons |= WF_DOWN;
    if (k['E'] || (in->pad_down & SP_PAD_X)) cmd->buttons |= WF_USE;
    if (k['R'] || (in->pad_down & SP_PAD_RB)) cmd->buttons |= WF_RELOAD;
    if (k['F'] || (in->pad_down & SP_PAD_UP)) cmd->buttons |= WF_SEAT;
    if (v->slot) cmd->buttons |= WF_SLOT2;
    cmd->aim_x = v->yaw / 180.0f;
    cmd->aim_y = v->pitch / 90.0f;
    v->zoom = (cmd->buttons & WF_ALT) ? fminf(1.0f, v->zoom + 0.12f) : fmaxf(0.0f, v->zoom - 0.12f);
}

/* ---- eyes ---- */
static void look_from(SpCamera *c, const float eye[3], float yaw, float pitch) {
    float d[3];
    wf_dir(yaw, pitch, d);
    for (int k = 0; k < 3; k++) { c->eye[k] = eye[k]; c->aim[k] = eye[k] + d[k] * 50.0f; }
}
static void view_camera(void *p, uint32_t now, SpCamera *c) {
    WfView *v = (WfView *)p;
    const WfMe *me = &v->see.now.me;
    float dt = (float)sp_since(now, v->frame_ms) * 0.001f;
    if (dt > 0.1f) dt = 0.1f;
    v->frame_ms = now;
    c->sky_top = sp_rgb(0.30f, 0.50f, 0.76f); c->sky_low = sp_rgb(0.78f, 0.83f, 0.85f);
    c->fog_near = 500.0f; c->fog_far = 2500.0f; c->fov_deg = 74.0f; c->near_plane = 0.3f; c->far_plane = 4200.0f;
    v->first_person = 0;
    v->kick = fmaxf(0.0f, v->kick - dt * 9.0f);
    v->shake = fmaxf(0.0f, v->shake - dt * 2.2f);
    if (!v->in_session || !v->see.have) {        /* drifting over the field */
        float t = (float)(now % 240000u) / 240000.0f * 6.2831853f;
        const float eye[3] = { cosf(t) * 420.0f, 95.0f, sinf(t) * 420.0f };
        look_from(c, eye, atan2f(eye[0], eye[2]) * 57.29578f + 25.0f, -11.0f);
        v->cam = *c;
        return;
    }
    const SpPose self = sp_track_at(&v->see.self, now);
    float eye[3] = { self.pos[0], self.pos[1] + WF_EYE, self.pos[2] };
    if (!me->alive) {                            /* where you fell, from above */
        eye[1] += 9.0f;
        look_from(c, eye, v->yaw, -48.0f);
        memcpy(v->at, eye, sizeof v->at);
    } else if (me->ride < 0 || !v->see.car[me->ride].at.live) {
        int w = wf_kit_weapon(me->kit, me->slot);
        float speed = sqrtf(me->vel[0] * me->vel[0] + me->vel[2] * me->vel[2]);
        v->step += speed * dt * 1.9f;
        v->first_person = 1;
        c->near_plane = 0.1f;
        c->fov_deg = 74.0f + ((w == WF_SNIPER ? 13.0f : 46.0f) - 74.0f) * v->zoom;
        look_from(c, eye, v->yaw + (rnd() - 0.5f) * v->shake * 2.0f, v->pitch + v->kick * (w == WF_SNIPER ? 1.6f : 0.35f) + (rnd() - 0.5f) * v->shake * 2.0f);
        memcpy(v->at, eye, sizeof v->at);
    } else {
        const WfCarNews *car = &v->see.car[me->ride].last;
        const SpPose q = wf_car_pose(v, me->ride, now);
        memcpy(eye, q.pos, sizeof eye);
        memcpy(v->at, q.pos, sizeof v->at);
        if (me->seat) {                          /* behind the gun */
            eye[1] += car->kind == WF_HELI ? -0.4f : 1.75f;
            v->first_person = 1;
            c->near_plane = 0.1f;
            c->fov_deg = 74.0f - 24.0f * v->zoom;
            look_from(c, eye, v->yaw + (rnd() - 0.5f) * v->shake, v->pitch + v->kick * 0.25f);
        } else {
            static const float back[4] = { 7.5f, 11.0f, 15.0f, 14.0f }, up[4] = { 2.2f, 3.4f, 3.0f, 3.6f };
            float d[3], want = back[car->kind];
            wf_dir(v->yaw, v->pitch, d);
            for (int k = 0; k < 3; k++) d[k] = -d[k];
            eye[1] += up[car->kind];
            float room = wf_ray(eye, d, want + 0.6f) - 0.6f;
            if (room < 1.5f) room = 1.5f;
            v->cam_dist = room < v->cam_dist ? room : v->cam_dist + (room - v->cam_dist) * fminf(1.0f, dt * 6.0f);
            for (int k = 0; k < 3; k++) eye[k] += d[k] * v->cam_dist;
            float low = wf_ground(eye[0], eye[2]) + 0.6f;
            if (eye[1] < low) eye[1] = low;
            c->fov_deg = car->kind == WF_TANK ? 70.0f - 42.0f * v->zoom : 76.0f;
            look_from(c, eye, v->yaw + (rnd() - 0.5f) * v->shake * 1.5f, v->pitch + (rnd() - 0.5f) * v->shake * 1.5f);
        }
    }
    v->cam = *c;
}

static void motors(WfView *v, uint32_t now) {    /* the four loudest machines about */
    static const float hz[4] = { 62, 34, 78, 46 }, more[4] = { 70, 30, 70, 14 }, loud[4] = { 0.30f, 0.50f, 0.55f, 0.60f }, rough[4] = { 0.25f, 0.55f, 0.3f, 0.45f };
    struct { float gain, pan; int i; } pick[WF_MOTORS] = { { 0, 0, -1 }, { 0, 0, -1 }, { 0, 0, -1 }, { 0, 0, -1 } };
    for (int i = 0; i < WF_PADS; i++) {
        const WfSeenCar *c = &v->see.car[i];
        if (!c->at.live || (!c->last.crew[0] && c->last.throttle < 0.05f)) continue;
        const SpPose p = wf_car_pose(v, i, now);
        float d, pan;
        hear(v, p.pos, &d, &pan);
        float g = loud[c->last.kind] / (1.0f + d * d / (c->last.kind >= WF_PLANE ? 5200.0f : 1100.0f)) * (i == v->see.now.me.ride ? 0.55f : 1.0f);
        int at = WF_MOTORS;
        while (at > 0 && g > pick[at - 1].gain) at--;
        if (at == WF_MOTORS) continue;
        memmove(&pick[at + 1], &pick[at], sizeof pick[0] * (size_t)(WF_MOTORS - 1 - at));
        pick[at].gain = g; pick[at].pan = i == v->see.now.me.ride ? 0.0f : pan; pick[at].i = i;
    }
    sp_audio_lock();
    for (int k = 0; k < WF_MOTORS; k++) {
        WfMotor *m = &v->snd.motor[k];
        m->gain_to = pick[k].i < 0 ? 0.0f : pick[k].gain;
        if (pick[k].i < 0) continue;
        const WfCarNews *c = &v->see.car[pick[k].i].last;
        float speed = sqrtf(c->vel[0] * c->vel[0] + c->vel[2] * c->vel[2]) / ((float)wf_vehicle_speed_cms(c->kind) * 0.01f);
        m->hz_to = hz[c->kind] + more[c->kind] * (c->throttle * 0.45f + speed * 0.55f);
        m->pan_to = pick[k].pan; m->rough = rough[c->kind]; m->chop = c->kind == WF_HELI ? 0.75f : 0.0f;
    }
    sp_audio_unlock();
}
static void view_world(void *p, uint32_t now) {
    WfView *v = (WfView *)p;
    wf_paint_field(v, now);
    if (!v->in_session || !v->see.have) return;
    const WfNews *n = &v->see.now;
    static uint32_t last;
    float dt = (float)sp_since(now, last) * 0.001f;
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    for (int i = 1; i <= WF_PLAYERS; i++) {
        const WfSeenMan *m = &v->see.man[i];
        if (!m->at.live || i == v->see.me || sp_since(now, m->told_ms) > 6000) continue;
        SpPose q = sp_track_at(&m->at, now);
        if (m->last.grounded) { float g = wf_stand(q.pos[0], q.pos[2], q.pos[1] + 0.3f, 0.6f); if (fabsf(g - q.pos[1]) < 1.2f) q.pos[1] = g; }
        wf_paint_man(q.pos, q.ang[0], q.ang[1], n->team[i], wf_kit_weapon(m->last.kit, m->last.slot), m->last.moving, m->last.chute, now);
        if (m->last.firing) { float d[3]; wf_dir(q.ang[0], q.ang[1], d); sp_puff(q.pos[0] + d[0] * 1.3f, q.pos[1] + 1.36f + d[1] * 1.3f, q.pos[2] + d[2] * 1.3f, 0.35f + rnd() * 0.25f, sp_rgba(1, 0.8f, 0.4f, 0.9f), 1); }
    }
    int smoke = sp_since(now, v->smoke_ms) > 60;
    if (smoke) v->smoke_ms = now;
    for (int i = 0; i < WF_PADS; i++) {
        const WfSeenCar *c = &v->see.car[i];
        if (!c->at.live) continue;
        const SpPose q = wf_car_pose(v, i, now), a = sp_track_at(&c->aim, now);
        if (i == n->me.ride && v->first_person && c->last.kind == WF_HELI) continue;            /* inside it */
        wf_paint_car(&q, &a, &c->last, now);
        if (smoke && c->last.hp < 90) puff(v, q.pos, 1.5f, 1.5f, 1.4f, 2.4f, 1.6f, -2.5f, sp_rgba(0.16f, 0.15f, 0.15f, 0.55f), 0);
        if (smoke && c->last.hp < 47) puff(v, q.pos, 1.6f, 1.5f, 1.3f, 0.8f, 0.4f, -3.0f, sp_rgba(1.0f, 0.5f, 0.12f, 0.8f), 1);
        if (smoke && c->last.kind <= WF_TANK && fabsf(c->last.vel[0]) + fabsf(c->last.vel[2]) > 6.0f) { const float back[3] = { q.pos[0], q.pos[1] - 0.8f, q.pos[2] }; puff(v, back, 2.0f, 0.8f, 1.0f, 2.2f, 0.9f, -0.4f, sp_rgba(0.56f, 0.49f, 0.37f, 0.35f), 0); }
    }
    /* what is in the air */
    for (int i = 0; i < WF_FLYING; i++) {
        WfFlying *f = &v->flying[i];
        if (!f->on) continue;
        f->v[1] -= 9.8f * (float)wf_weapon_drop_permille(f->w) * 0.001f * dt;
        for (int k = 0; k < 3; k++) f->p[k] += f->v[k] * dt;
        float g = wf_ground(f->p[0], f->p[2]);
        if (f->p[1] < g) { if (f->w == WF_GRENADE) { f->p[1] = g + 0.08f; f->v[1] *= -0.3f; f->v[0] *= 0.55f; f->v[2] *= 0.55f; } else if (f->p[1] < g - 3.0f) f->on = 0; }
        if (sp_since(now, f->born) > 9000) f->on = 0;
        if (f->w == WF_BOMB) { sp_box3(f->p[0], f->p[1], f->p[2], 0.5f, 0.5f, 1.4f, sp_rgb(0.2f, 0.22f, 0.2f)); continue; }
        if (f->w == WF_GRENADE) { sp_box3(f->p[0], f->p[1] + 0.05f, f->p[2], 0.14f, 0.14f, 0.14f, sp_rgb(0.2f, 0.3f, 0.16f)); continue; }
        sp_puff(f->p[0], f->p[1], f->p[2], f->w == WF_CANNON ? 0.5f : 0.8f, sp_rgba(1, 0.75f, 0.4f, 1), 1);
        if (f->w != WF_CANNON && smoke) puff(v, f->p, 0.2f, 0.4f, 0.5f, 1.4f, 0.9f, 0, sp_rgba(0.75f, 0.75f, 0.75f, 0.45f), 0);
    }
    for (int i = 0; i < WF_TRACERS; i++) {
        const WfTracer *t = &v->tracer[i];
        uint32_t age = sp_since(now, t->ms);
        if (!t->ms || age > 90) continue;
        float d[3] = { t->b[0] - t->a[0], t->b[1] - t->a[1], t->b[2] - t->a[2] }, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), at = (float)age / 90.0f;
        float s0 = at * 0.9f, s1 = fminf(1.0f, s0 + fminf(0.5f, 26.0f / fmaxf(len, 1.0f)));
        const float a[3] = { t->a[0] + d[0] * s0, t->a[1] + d[1] * s0, t->a[2] + d[2] * s0 }, b[3] = { t->a[0] + d[0] * s1, t->a[1] + d[1] * s1, t->a[2] + d[2] * s1 };
        sp_line3(a, b, t->w >= WF_CANNON ? 2.5f : 1.5f, sp_rgba(1.0f, 0.85f, 0.5f, 0.75f));
    }
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < WF_PUFFS; i++) {
        WfPuff *q = &v->puff[i];
        if (q->age >= q->life || q->glow != pass) continue;
        q->age += dt;
        q->v[1] -= q->fall * dt;
        for (int k = 0; k < 3; k++) q->p[k] += q->v[k] * dt;
        if (q->fall > 5.0f && q->p[1] < wf_ground(q->p[0], q->p[2])) { q->age = q->life; continue; }
        q->size += q->grow * dt;
        SpColor c = q->c;
        c.a *= 1.0f - q->age / q->life;
        sp_puff(q->p[0], q->p[1], q->p[2], q->size, c, q->glow);
    }
    motors(v, now);
    if (v->first_person && n->me.alive) {
        if (v->kick > 0.55f && n->me.hp > 0) { float d[3], r[3]; wf_dir(v->yaw, v->pitch, d); wf_dir(v->yaw - 90.0f, 0, r); float s = 0.24f * (1.0f - v->zoom); sp_puff(v->at[0] + d[0] * 1.5f + r[0] * s, v->at[1] + d[1] * 1.5f - 0.15f, v->at[2] + d[2] * 1.5f + r[2] * s, 0.3f + rnd() * 0.2f, sp_rgba(1, 0.8f, 0.4f, 0.8f), 1); }
        wf_paint_hand(v, now);
    }
}
static void view_hud(void *p, uint32_t now) { wf_hud((const WfView *)p, now); }
static void view_mix(void *p, float *lr, int frames) { wf_sound_mix(&((WfView *)p)->snd, lr, frames); }

static void view_menu(void *p, const SpInput *in, uint32_t now, SpLaunch *out) {
    WfView *v = (WfView *)p;
    int dir;
    out->go = sp_menu_step(&v->menu, in, 2, &dir);
    if (v->menu.row == 0 && dir) { int step = in->down[SP_KEY_LSHIFT] ? 1 : 10; v->bots = v->bots >= WF_PLAYERS - 1 && dir < 0 ? (step == 1 ? WF_PLAYERS - 2 : 70) : v->bots + dir * step; if (v->bots > WF_PLAYERS - 1) v->bots = WF_PLAYERS - 1; if (v->bots < 0) v->bots = 0; }
    out->bots = v->bots;
    char bots[32], blurb[64];
    snprintf(bots, sizeof bots, "%d", v->bots);
    snprintf(blurb, sizeof blurb, "%d ON %d - FIVE FLAGS - LAND AND AIR", (v->bots + 2) / 2, (v->bots + 1) / 2);
    const SpMenuRow rows[2] = { { "BOTS", bots }, { "TO BATTLE", NULL } };
    sp_menu_draw(&v->menu, "WARFORGE", rows, 2, blurb, sp_rgb(0.28f, 0.42f, 0.24f), now);
}
const SpView WF_VIEW = { view_create, view_destroy, view_menu, view_session, view_snapshot, view_input, view_camera, view_world, view_hud, view_mix };
