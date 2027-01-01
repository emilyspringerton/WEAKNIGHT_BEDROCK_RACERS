#include "wf_wire.h"
#include <stdlib.h>
#include <string.h>
#include "rules/rules.h"

typedef struct { uint8_t *p, *end; int bad; } Out;
typedef struct { const uint8_t *p, *end; int bad; } In;

static void w8(Out *o, int v) { if (o->p < o->end) *o->p++ = (uint8_t)v; else o->bad = 1; }
static void w16(Out *o, int v) { w8(o, v & 255); w8(o, (v >> 8) & 255); }
static void wf(Out *o, float f) { uint32_t u; memcpy(&u, &f, 4); w16(o, (int)(u & 0xffffu)); w16(o, (int)(u >> 16)); }
static int clamp(float v, int lo, int hi) { v = floorf(v + 0.5f); return v < (float)lo ? lo : (v > (float)hi ? hi : (int)v); }
static void wq(Out *o, float v, float unit) { w16(o, clamp(v / unit, -32768, 32767)); }
static void wb(Out *o, float v, float unit) { w8(o, clamp(v / unit, -128, 127)); }
static void wp(Out *o, const float p[3]) { for (int k = 0; k < 3; k++) wq(o, p[k], 0.05f); }
static void wbits(Out *o, const uint8_t *on, int from, int n) { for (int i = 0; i < n; i += 8) { int b = 0; for (int k = 0; k < 8 && i + k < n; k++) b |= (on[from + i + k] != 0) << k; w8(o, b); } }

static int r8(In *i) { if (i->p < i->end) return *i->p++; i->bad = 1; return 0; }
static int r16(In *i) { int a = r8(i); return a | r8(i) << 8; }
static float rf(In *i) { uint32_t u = (uint32_t)r16(i); u |= (uint32_t)r16(i) << 16; float f; memcpy(&f, &u, 4); if (!isfinite(f)) { i->bad = 1; f = 0.0f; } return f; }
static float rq(In *i, float unit) { return (float)(int16_t)r16(i) * unit; }
static float rb(In *i, float unit) { return (float)(int8_t)r8(i) * unit; }
static void rp(In *i, float p[3]) { for (int k = 0; k < 3; k++) p[k] = rq(i, 0.05f); }
static void rbits(In *in, uint8_t *on, int from, int n) { for (int i = 0; i < n; i += 8) { int b = r8(in); for (int k = 0; k < 8 && i + k < n; k++) on[from + i + k] = (uint8_t)(b >> k & 1); } }

/* ---- out ---- */
static int left(uint32_t now, uint32_t then, int unit) { int32_t d = (int32_t)(then - now); return then && d > 0 ? clamp((float)d / (float)unit + 0.5f, 1, 255) : 0; }

static void pack_me(const WfSim *s, int id, Out *o) {
    const WfSoldier *m = &s->man[id];
    const WfGun *a = &m->gun[m->slot], *b = &m->gun[1 - m->slot];
    int spare_a = a->mags, spare_b = b->mags;
    if (m->ride >= 0) { a = &s->car[m->ride].gun[m->seat][0]; b = &s->car[m->ride].gun[m->seat][1]; spare_a = spare_b = 0; }
    w8(o, m->team | m->alive << 1 | m->kit << 2 | m->slot << 4 | m->seat << 5);
    w8(o, m->ride < 0 ? 255 : m->ride);
    w8(o, clamp(ceilf(m->hp), 0, 255));
    w8(o, a->mag); w8(o, spare_a); w8(o, left(s->now, a->reload_ms, 50));
    w8(o, b->mag); w8(o, spare_b); w8(o, left(s->now, b->reload_ms, 50));
    w8(o, m->alive ? 0 : left(s->now, m->respawn_ms, 50));
    uint32_t out = m->ride >= 0 ? s->car[m->ride].outside_ms : m->outside_ms;
    w8(o, out ? 1 + left(s->now, out + (uint32_t)wf_outside_ms(), 50) : 0);
    w8(o, m->kills); w8(o, m->deaths); w16(o, m->score);
    for (int k = 0; k < 3; k++) wf(o, m->pos[k]);
    for (int k = 0; k < 3; k++) wq(o, m->vel[k], 0.01f);
}
static void pack_man(const WfSim *s, int id, Out *o) {
    const WfSoldier *m = &s->man[id];
    w8(o, id);
    w8(o, m->kit | m->slot << 2 | (s->now - m->fired_ms < 130) << 3 | m->sights << 4 | m->chute << 5 | m->moving << 6 | m->grounded << 7);
    wp(o, m->pos);
    for (int k = 0; k < 3; k++) wb(o, m->vel[k], 0.25f);
    w8(o, clamp(wf_wrap(m->yaw) / 360.0f * 256.0f, -128, 127)); wb(o, m->pitch, 0.75f);
}
static void pack_car(const WfSim *s, int i, Out *o) {
    const WfVehicle *v = &s->car[i];
    float ay = v->aim_yaw, ap = v->aim_pitch;
    if (v->kind != WF_TANK) { const int g = v->crew[1]; ay = g ? s->man[g].yaw : v->yaw; ap = g ? s->man[g].pitch : 0.0f; }
    w8(o, i);
    w8(o, v->kind | (v->team > 0) << 2 | v->landed << 3 | (s->now - v->fired_ms[0] < 130) << 4 | (s->now - v->fired_ms[1] < 130) << 5 | (v->team < 0) << 6);
    wp(o, v->pos);
    for (int k = 0; k < 3; k++) wb(o, v->vel[k], 1.0f);
    wq(o, wf_wrap(v->yaw), 0.01f); wb(o, v->pitch, 0.75f); wb(o, v->roll, 0.75f);
    wq(o, wf_wrap(ay), 0.01f); wb(o, ap, 0.75f);
    w8(o, clamp(ceilf(v->hp / (float)wf_vehicle_hp(v->kind) * 255.0f), 0, 255));
    w8(o, clamp(v->throttle * 255.0f, 0, 255));
    w8(o, v->crew[0]); w8(o, v->crew[1]);
}
#define MAN_BYTES 13
#define CAR_BYTES 22

static float gap(const float a[3], const float b[3]) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }

/* events from the last three packets that this player could tell of: his own, then the loud, then the near */
static void pack_events(const WfSim *s, int id, Out *o, int room) {
    const float *eye = s->man[id].pos;
    struct { float rank; const WfEvent *e; } pick[96];
    int n = 0;
    uint32_t life = (uint32_t)(3 * 3);
    for (uint32_t back = 1; back <= WF_EVENTS && back <= s->ev_seq; back++) {
        const WfEvent *e = &s->ev[(s->ev_seq - back) % WF_EVENTS];
        if (s->tick - e->tick >= life) break;
        if (e->to && e->to != id) continue;
        float rank = 0.0f, d = gap(eye, e->p);
        if (e->type == WF_EV_SHOT) { float d2 = gap(eye, e->q); rank = 200.0f + (d2 < d ? d2 : d); if (rank > 620.0f) continue; }
        else if (e->type == WF_EV_LAUNCH || e->type == WF_EV_BOOM) { rank = 20.0f + d * 0.3f; if (d > 1300.0f) continue; }
        else if (e->type == WF_EV_KILL) rank = e->a == id || e->b == id ? 1.0f : 150.0f;
        if (n == 96) break;
        int at = n++;
        while (at > 0 && pick[at - 1].rank > rank) { pick[at] = pick[at - 1]; at--; }
        pick[at].rank = rank; pick[at].e = e;
    }
    uint8_t *count = o->p;
    w8(o, 0);
    int sent = 0;
    for (int i = 0; i < n && sent < WF_NEWS_EVENTS; i++) {
        const WfEvent *e = pick[i].e;
        int size = 3 + (e->type == WF_EV_SHOT ? 15 : (e->type == WF_EV_LAUNCH ? 14 : (e->type == WF_EV_BOOM ? 8 : (e->type == WF_EV_HURT ? 7 : 3))));
        if (size > room) continue;
        room -= size;
        sent++;
        w8(o, e->type); w16(o, (int)(e->seq & 0xffffu));
        switch (e->type) {
        case WF_EV_SHOT: w8(o, e->a); w8(o, e->w); w8(o, e->b); wp(o, e->p); wp(o, e->q); break;
        case WF_EV_LAUNCH: w8(o, e->a); w8(o, e->w); wp(o, e->p); for (int k = 0; k < 3; k++) wq(o, e->q[k], 0.05f); break;
        case WF_EV_BOOM: w8(o, e->w); w8(o, e->a); wp(o, e->p); break;
        case WF_EV_HURT: w8(o, e->w); wp(o, e->p); break;
        default: w8(o, e->a); w8(o, e->b); w8(o, e->w); break;
        }
    }
    *count = (uint8_t)sent;
}

typedef struct { float owed; int i; } Due;
static int by_debt(const void *a, const void *b) { float x = ((const Due *)a)->owed, y = ((const Due *)b)->owed; return x < y ? 1 : (x > y ? -1 : 0); }

int wf_pack(WfSim *s, int id, uint8_t *out, int cap) {
    Out o = { out, out + cap, 0 };
    WfSoldier *m = &s->man[id];
    uint8_t foot[WF_PLAYERS + 1], alive[WF_PLAYERS + 1], here[WF_PLAYERS + 1], team[WF_PLAYERS + 1], live[WF_PADS];
    for (int i = 1; i <= WF_PLAYERS; i++) {
        const WfSoldier *x = &s->man[i];
        here[i] = (uint8_t)x->present; alive[i] = (uint8_t)(x->present && x->alive); foot[i] = alive[i] && x->ride < 0; team[i] = (uint8_t)x->team;
    }
    for (int i = 0; i < WF_PADS; i++) live[i] = (uint8_t)s->car[i].live;
    w8(&o, 'B');
    w8(&o, s->phase | s->winner << 1);
    w16(&o, s->tickets[0] > 0 ? s->tickets[0] : 0); w16(&o, s->tickets[1] > 0 ? s->tickets[1] : 0);
    w8(&o, s->phase == WF_PHASE_RESULTS ? left(s->now, s->phase_ms + (uint32_t)wf_results_ms(), 100) : 0);
    for (int f = 0; f < WF_FLAGS; f++) { w8(&o, s->flag[f].owner + 1); wb(&o, s->flag[f].way, 10.0f); }
    wbits(&o, here, 1, WF_PLAYERS); wbits(&o, alive, 1, WF_PLAYERS); wbits(&o, foot, 1, WF_PLAYERS); wbits(&o, team, 1, WF_PLAYERS); wbits(&o, live, 0, WF_PADS);
    pack_me(s, id, &o);

    w8(&o, WF_NEWS_ROWS);
    for (int k = 0; k < WF_NEWS_ROWS; k++) {
        int r = s->row[id] = s->row[id] % WF_PLAYERS + 1;
        for (int t = 0; t < WF_PLAYERS && !here[r]; t++) r = s->row[id] = r % WF_PLAYERS + 1;
        const WfSoldier *x = &s->man[r];
        w8(&o, r); w8(&o, x->kills); w8(&o, x->deaths); w16(&o, x->score);
    }
    pack_events(s, id, &o, 330);

    Due due[WF_PLAYERS + WF_PADS];
    int n = 0;
    for (int i = 1; i <= WF_PLAYERS; i++) {
        if (i == id || !foot[i]) { s->owed[id][i] = 0.0f; continue; }
        float d = gap(m->pos, s->man[i].pos);
        s->owed[id][i] += 1.0f + 260.0f / (d + 8.0f);
        due[n].owed = s->owed[id][i]; due[n++].i = i;
    }
    for (int i = 0; i < WF_PADS; i++) {
        float *owe = &s->owed[id][WF_PLAYERS + 1 + i];
        if (!live[i]) { *owe = 0.0f; continue; }
        float d = gap(m->pos, s->car[i].pos);
        *owe += i == m->ride ? 1e6f : ((s->car[i].crew[0] || s->car[i].crew[1]) ? 2.0f + 700.0f / (d + 15.0f) : 0.6f + 60.0f / (d + 15.0f));
        due[n].owed = *owe; due[n++].i = WF_PLAYERS + 1 + i;
    }
    qsort(due, (size_t)n, sizeof due[0], by_debt);
    int men = 0, cars = 0, room = (int)(o.end - o.p) - 2;
    for (int k = 0; k < n; k++) {                /* who gets in: dearest first; then they are written, men before machines */
        int size = due[k].i <= WF_PLAYERS ? MAN_BYTES : CAR_BYTES;
        if (size > room) { due[k].owed = -1.0f; if (room < MAN_BYTES) { n = k; break; } continue; }
        room -= size;
        if (size == MAN_BYTES) men++; else cars++;
        s->owed[id][due[k].i] = 0.0f;
    }
    w8(&o, men);
    for (int k = 0; k < n; k++) if (due[k].owed >= 0.0f && due[k].i <= WF_PLAYERS) pack_man(s, due[k].i, &o);
    w8(&o, cars);
    for (int k = 0; k < n; k++) if (due[k].owed >= 0.0f && due[k].i > WF_PLAYERS) pack_car(s, due[k].i - WF_PLAYERS - 1, &o);
    return o.bad ? 0 : (int)(o.p - out);
}

/* ---- in: nothing in the packet is believed until it has been checked ---- */
int wf_unpack(const uint8_t *buf, int len, WfNews *n) {
    In i = { buf, buf + len, 0 };
    memset(n, 0, sizeof *n);
    if (r8(&i) != 'B') return 0;
    int b = r8(&i);
    n->phase = b & 1; n->winner = b >> 1 & 1;
    n->tickets[0] = r16(&i); n->tickets[1] = r16(&i);
    n->results_ms = r8(&i) * 100;
    for (int f = 0; f < WF_FLAGS; f++) { n->flag[f].owner = r8(&i) - 1; if (n->flag[f].owner > 1) return 0; n->flag[f].way = (int)rb(&i, 1.0f); }
    rbits(&i, n->present, 1, WF_PLAYERS); rbits(&i, n->alive, 1, WF_PLAYERS); rbits(&i, n->on_foot, 1, WF_PLAYERS); rbits(&i, n->team, 1, WF_PLAYERS); rbits(&i, n->car_live, 0, WF_PADS);
    WfMe *m = &n->me;
    b = r8(&i);
    m->team = b & 1; m->alive = b >> 1 & 1; m->kit = b >> 2 & 3; m->slot = b >> 4 & 1; m->seat = b >> 5 & 1;
    m->ride = r8(&i); if (m->ride == 255) m->ride = -1; else if (m->ride >= WF_PADS) return 0;
    m->hp = r8(&i);
    m->mag = r8(&i); m->mags = r8(&i); m->reload_ms = r8(&i) * 50;
    m->alt_mag = r8(&i); m->alt_mags = r8(&i); m->alt_reload_ms = r8(&i) * 50;
    m->respawn_ms = r8(&i) * 50; m->outside_ms = r8(&i) * 50;
    m->kills = r8(&i); m->deaths = r8(&i); m->score = r16(&i);
    for (int k = 0; k < 3; k++) m->pos[k] = rf(&i);
    for (int k = 0; k < 3; k++) m->vel[k] = rq(&i, 0.01f);
    n->rows = r8(&i);
    if (n->rows > WF_NEWS_ROWS) return 0;
    for (int k = 0; k < n->rows; k++) { WfRow *r = &n->row[k]; r->id = r8(&i); r->kills = r8(&i); r->deaths = r8(&i); r->score = r16(&i); if (r->id < 1 || r->id > WF_PLAYERS) return 0; }
    n->events = r8(&i);
    if (n->events > WF_NEWS_EVENTS) return 0;
    for (int k = 0; k < n->events && !i.bad; k++) {
        WfEventNews *e = &n->ev[k];
        e->type = r8(&i); e->seq = (uint16_t)r16(&i);
        switch (e->type) {
        case WF_EV_SHOT: e->a = r8(&i); e->w = r8(&i); e->b = r8(&i); rp(&i, e->p); rp(&i, e->q); break;
        case WF_EV_LAUNCH: e->a = r8(&i); e->w = r8(&i); rp(&i, e->p); for (int j = 0; j < 3; j++) e->q[j] = rq(&i, 0.05f); break;
        case WF_EV_BOOM: e->w = r8(&i); e->a = r8(&i); rp(&i, e->p); break;
        case WF_EV_HURT: e->w = r8(&i); rp(&i, e->p); break;
        case WF_EV_KILL: case WF_EV_HIT: case WF_EV_FLAG: e->a = r8(&i); e->b = r8(&i); e->w = r8(&i); if (e->type == WF_EV_FLAG) e->b = (int8_t)e->b; break;
        default: return 0;
        }
        if (e->w > WF_OUTSIDE || (e->type == WF_EV_KILL && (e->a > WF_PLAYERS || e->b > WF_PLAYERS)) || (e->type == WF_EV_FLAG && (e->a >= WF_FLAGS || e->b > 1))) return 0;
    }
    n->men = r8(&i);
    if (n->men > WF_PLAYERS) return 0;
    for (int k = 0; k < n->men; k++) {
        WfManNews *x = &n->man[k];
        x->id = r8(&i); b = r8(&i);
        if (x->id < 1 || x->id > WF_PLAYERS) return 0;
        x->kit = b & 3; x->slot = b >> 2 & 1; x->firing = b >> 3 & 1; x->sights = b >> 4 & 1; x->chute = b >> 5 & 1; x->moving = b >> 6 & 1; x->grounded = b >> 7 & 1;
        rp(&i, x->pos);
        for (int j = 0; j < 3; j++) x->vel[j] = rb(&i, 0.25f);
        x->yaw = rb(&i, 360.0f / 256.0f); x->pitch = rb(&i, 0.75f);
    }
    n->cars = r8(&i);
    if (n->cars > WF_PADS) return 0;
    for (int k = 0; k < n->cars; k++) {
        WfCarNews *v = &n->car[k];
        v->slot = r8(&i); b = r8(&i);
        if (v->slot >= WF_PADS) return 0;
        v->kind = b & 3; v->team = (b >> 6 & 1) ? -1 : (b >> 2 & 1); v->landed = b >> 3 & 1; v->firing[0] = b >> 4 & 1; v->firing[1] = b >> 5 & 1;
        rp(&i, v->pos);
        for (int j = 0; j < 3; j++) v->vel[j] = rb(&i, 1.0f);
        v->yaw = rq(&i, 0.01f); v->pitch = rb(&i, 0.75f); v->roll = rb(&i, 0.75f);
        v->aim_yaw = rq(&i, 0.01f); v->aim_pitch = rb(&i, 0.75f);
        v->hp = r8(&i); v->throttle = (float)r8(&i) / 255.0f;
        v->crew[0] = r8(&i); v->crew[1] = r8(&i);
        if (v->crew[0] > WF_PLAYERS || v->crew[1] > WF_PLAYERS) return 0;
    }
    return !i.bad && i.p == i.end;
}

int wf_seen_take(WfSeen *s, int me, const uint8_t *buf, int len, uint32_t now, WfEventNews *fresh) {
    WfNews n;
    if (!wf_unpack(buf, len, &n)) return -1;
    int was_ride = s->have ? s->now.me.ride : -1, was_alive = s->have && s->now.me.alive, count = 0;
    s->now = n;
    s->me = me;
    s->have = 1;
    for (int i = 1; i <= WF_PLAYERS; i++) if (!n.on_foot[i]) s->man[i].at.live = 0;
    for (int i = 0; i < WF_PADS; i++) if (!n.car_live[i]) s->car[i].at.live = s->car[i].aim.live = 0;
    for (int k = 0; k < n.men; k++) {
        const WfManNews *x = &n.man[k];
        WfSeenMan *m = &s->man[x->id];
        const SpPose p = { { x->pos[0], x->pos[1], x->pos[2] }, { x->yaw, x->pitch, 0 } };
        const float v[3] = { x->vel[0] * 0.001f, x->grounded ? 0.0f : x->vel[1] * 0.001f, x->vel[2] * 0.001f };
        sp_track_put(&m->at, now, &p, v, 9.0f);
        m->last = *x;
        m->told_ms = now;
    }
    for (int k = 0; k < n.cars; k++) {
        const WfCarNews *x = &n.car[k];
        WfSeenCar *c = &s->car[x->slot];
        const SpPose p = { { x->pos[0], x->pos[1], x->pos[2] }, { x->yaw, x->pitch, x->roll } }, a = { { 0, 0, 0 }, { x->aim_yaw, x->aim_pitch, 0 } };
        const float v[3] = { x->vel[0] * 0.001f, x->vel[1] * 0.001f, x->vel[2] * 0.001f }, still[3] = { 0, 0, 0 };
        sp_track_put(&c->at, now, &p, v, 30.0f);
        sp_track_put(&c->aim, now, &a, still, 1.0f);
        c->last = *x;
        c->told_ms = now;
    }
    for (int k = 0; k < n.rows; k++) s->row[n.row[k].id] = n.row[k];
    const SpPose p = { { n.me.pos[0], n.me.pos[1], n.me.pos[2] }, { 0, 0, 0 } };
    const float v[3] = { n.me.vel[0] * 0.001f, n.me.vel[1] * 0.001f, n.me.vel[2] * 0.001f };
    if (was_ride != n.me.ride || was_alive != n.me.alive) s->self.live = 0;
    sp_track_put(&s->self, now, &p, v, 6.0f);
    for (int k = 0; k < n.events; k++) {
        int old = 0;
        for (int j = 0; j < 128 && !old; j++) old = s->done[j] == (uint16_t)(n.ev[k].seq + 1u);       /* +1: 0 is an empty place */
        if (old) continue;
        s->done[s->done_at] = (uint16_t)(n.ev[k].seq + 1u);
        s->done_at = (s->done_at + 1) % 128;
        fresh[count++] = n.ev[k];
    }
    return count;
}
