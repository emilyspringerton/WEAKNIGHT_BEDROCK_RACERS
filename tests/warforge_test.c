/* warforge_test.c -- the war without a window. Each machine is driven by hand for a moment, flags and tickets are counted,
 * the packets are read back and then tampered with, and at the end eighty bots fight for three minutes over real sockets. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../warforge/wf_wire.h"
#include "../warforge/rules/rules.h"
#include "../engine/sp_host.h"

extern const SpGame WARFORGE;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static WfSim S;
static uint32_t now = 1000;

static void tick(int n) { while (n--) { now += 16; wf_sim_tick(&S, now); } }
static void fresh(int men) { S.quiet = 1; wf_sim_init(&S, 7, now); for (int i = 1; i <= men; i++) wf_sim_join(&S, i); }
static void deploy(int id) { S.man[id].cmd.buttons = WF_USE | WF_HOME << WF_SPAWN_SHIFT; tick(140); S.man[id].cmd.buttons = 0; tick(1); CHECK(S.man[id].alive); }
static void put(int id, float x, float z) { WfSoldier *m = &S.man[id]; m->pos[0] = x; m->pos[2] = z; m->pos[1] = wf_ground(x, z); m->grounded = 1; m->vel[0] = m->vel[1] = m->vel[2] = 0; }
static void face(int id, float yaw, float pitch) { S.man[id].cmd.aim_x = wf_wrap(yaw) / 180.0f; S.man[id].cmd.aim_y = pitch / 90.0f; }
static void board(int id, int pad) { const WfVehicle *v = &S.car[pad]; put(id, v->pos[0] + 2.0f, v->pos[2]); tick(1); S.man[id].cmd.buttons = WF_USE; tick(1); S.man[id].cmd.buttons = 0; tick(1); }

static void machines(void) {
    fresh(2);
    CHECK(S.man[1].team != S.man[2].team);
    int w = S.man[1].team == 0 ? 1 : 2, e = 3 - w;
    deploy(w); deploy(e);
    CHECK(S.car[0].kind == WF_TANK && S.car[4].kind == WF_JEEP && S.car[7].kind == WF_PLANE && S.car[10].kind == WF_HELI);

    /* tank: out of the motor pool, over whatever is in front of it */
    board(w, 0);
    CHECK(S.man[w].ride == 0);
    float x0 = S.car[0].pos[0];
    S.man[w].cmd.fwd = 1; face(w, -60, 10);
    tick(600);
    printf("tank: %.0f m in 9.6 s, turret at %.0f\n", S.car[0].pos[0] - x0, S.car[0].aim_yaw);
    CHECK(S.car[0].live && S.car[0].pos[0] - x0 > 80.0f && fabsf(S.car[0].aim_yaw + 60.0f) < 1.0f);
    /* and its gun against a tank that shows its side, then its tail */
    S.man[w].cmd.fwd = 0; tick(120);
    WfVehicle *foe = &S.car[12];
    float shots[2];
    for (int k = 0; k < 2; k++) {
        int fired = 0;
        foe->live = 1; foe->hp = (float)wf_vehicle_hp(WF_TANK); foe->team = 1;
        while (foe->live && fired < 9) {
            float d[3];
            wf_dir(S.car[0].aim_yaw, 0, d);
            for (int j = 0; j < 3; j++) { foe->pos[j] = S.car[0].pos[j] + d[j] * 12.0f; foe->vel[j] = 0; }
            foe->pos[1] = wf_ground(foe->pos[0], foe->pos[2]) + wf_vehicle_base(WF_TANK);
            foe->yaw = S.car[0].aim_yaw + (k ? 0.0f : 180.0f);
            face(w, S.car[0].aim_yaw, atan2f(foe->pos[1] - S.car[0].pos[1] - 0.9f, 12.0f) * 57.3f);
            S.man[w].cmd.buttons = WF_FIRE; tick(8); S.man[w].cmd.buttons = 0; tick(212);
            fired++;
        }
        shots[k] = (float)fired;
    }
    printf("tank on tank: %.0f shells through the nose, %.0f through the tail\n", shots[0], shots[1]);
    CHECK(shots[0] >= 3 && shots[0] <= 5 && shots[1] == 2);
    S.man[w].cmd.buttons = WF_USE; tick(1); S.man[w].cmd.buttons = 0; tick(5);
    CHECK(S.man[w].ride < 0 && S.man[w].alive);

    /* plane: down the strip, up, round, and the pilot over the side with a parachute */
    board(w, 7);
    CHECK(S.man[w].ride == 7);
    WfVehicle *p = &S.car[7];
    S.man[w].cmd.fwd = 1; face(w, -90, 0);
    int roll = 0;
    while (p->landed && roll < 600) { face(w, -90, 15); tick(1); roll++; }
    float run = p->pos[0] - -1118.0f;
    face(w, -90, 20); tick(300);
    float up = p->pos[1] - wf_ground(p->pos[0], p->pos[2]);
    printf("plane: off the ground after %.0f m, %.0f m up 5 s later\n", run, up);
    CHECK(run > 30.0f && run < 200.0f && up > 50.0f);
    face(w, 90, 4); tick(420);
    CHECK(p->live && fabsf(wf_wrap(p->yaw - 90.0f)) < 12.0f);      /* a half turn in under seven seconds */
    face(w, -90, 4); tick(500);                                     /* back over the field */
    face(w, -90, 30); S.man[w].cmd.fwd = -1;
    float peak = 0;
    for (int k = 0; k < 720; k++) { tick(1); peak = fmaxf(peak, p->pos[1]); }
    float glide = sqrtf(p->vel[0] * p->vel[0] + p->vel[1] * p->vel[1] + p->vel[2] * p->vel[2]);
    printf("plane: engine off, nose up: slowed to %.0f m/s and %.0f m below its peak after 11.5 s\n", glide, peak - p->pos[1]);
    CHECK(p->live && glide < 32.0f && peak - p->pos[1] > 8.0f);      /* it does not hang there */
    fresh(1); deploy(1); board(1, 7); p = &S.car[7];
    p->landed = 0; p->pos[1] += 200.0f; p->vel[0] = 60.0f; S.man[1].cmd.fwd = 1; face(1, -90, 0); tick(10);
    S.man[1].cmd.buttons = WF_USE; tick(1); S.man[1].cmd.buttons = 0; S.man[1].cmd.fwd = 0;
    int chute = 0, t = 0;
    while (!S.man[1].grounded && t < 5000) { tick(1); t++; chute |= S.man[1].chute; }
    CHECK(chute && S.man[1].alive && S.man[1].hp > 90.0f && t > 600);

    /* helicopter: up, hang still, lean and go, set down */
    board(1, 10);
    WfVehicle *h = &S.car[10];
    CHECK(S.man[1].ride == 10);
    face(1, -90, 0); S.man[1].cmd.buttons = WF_JUMP; tick(500); S.man[1].cmd.buttons = 0; tick(150);
    float alt = h->pos[1] - wf_ground(h->pos[0], h->pos[2]), y = h->pos[1];
    tick(200);
    CHECK(alt > 25.0f && fabsf(h->pos[1] - y) < 1.0f);
    S.man[1].cmd.fwd = 1; tick(250);
    CHECK(h->vel[0] > 35.0f && h->pitch < -5.0f);
    S.man[1].cmd.fwd = 0; tick(300);
    S.man[1].cmd.buttons = WF_DOWN;
    for (t = 0; t < 4000 && !h->landed && h->live; t++) { S.man[1].cmd.buttons = h->vel[1] > -5.0f ? WF_DOWN : 0; tick(1); }
    printf("helicopter: hung at %.0f m, back down in one piece: %s\n", alt, h->live && h->landed ? "yes" : "no");
    CHECK(h->live && h->landed);
}
static void men_and_flags(void) {
    fresh(4);
    for (int i = 1; i <= 4; i++) deploy(i);
    int a = 1, b = 2;
    while (S.man[a].team) a++;
    while (!S.man[b].team) b++;
    /* a wall stops a bullet, open ground does not, and friends are not hit */
    put(a, -400, -30); put(b, -400, -70);
    S.man[b].shield_ms = 0;
    face(a, 0, atan2f(wf_ground(-400, -70) - wf_ground(-400, -30), 40) * 57.3f);
    S.man[a].cmd.buttons = WF_FIRE | WF_ALT;
    int t = 0;
    float eye[3] = { -400, wf_ground(-400, -30) + 1.6f, -30 }, chest[3] = { -400, wf_ground(-400, -70) + 1.2f, -70 };
    CHECK(wf_clear(eye, chest));
    while (S.man[b].alive && t < 400) { tick(1); t++; }
    printf("rifle at 40 m: down in %.2f s\n", t * 0.016f);
    CHECK(!S.man[b].alive && S.man[a].kills == 1 && S.tickets[1] == wf_start_tickets() - 1 && t < 250);
    S.man[a].cmd.buttons = 0;
    /* one man on a flag: twenty seconds, and then it is theirs, and then it bleeds */
    put(a, (float)wf_flag_x(0) + 3, (float)wf_flag_z(0) + 3);
    for (t = 0; S.flag[0].owner != 0 && t < 3000; t++) { put(a, (float)wf_flag_x(0) + 3, (float)wf_flag_z(0) + 3); tick(1); }
    printf("one man raises a flag in %.1f s\n", t * 0.016f);
    CHECK(t * 0.016f > 18.0f && t * 0.016f < 22.0f && S.man[a].score >= wf_score_capture());
    int before = S.tickets[1];
    tick(1250);
    CHECK(S.tickets[1] < before - 3 && S.tickets[0] == wf_start_tickets());
    /* the round ends, is counted, and starts again clean */
    S.tickets[1] = 1;
    tick(400);
    CHECK(S.phase == WF_PHASE_RESULTS && S.winner == 0);
    tick(wf_results_ms() / 16 + 5);
    CHECK(S.phase == WF_PHASE_BATTLE && S.tickets[1] == wf_start_tickets() && S.flag[0].owner == -1 && S.man[a].kills == 0);
    /* leaving takes you out of your machine */
    deploy(a); board(a, S.man[a].team * 12);
    CHECK(S.man[a].ride >= 0);
    wf_sim_leave(&S, a);
    CHECK(S.car[0].crew[0] == 0);
}
static void packets(void) {
    static WfNews n;
    static WfSeen seen;
    static WfEventNews fresh_ev[WF_NEWS_EVENTS];
    uint8_t buf[SP_MAX_SNAPSHOT + 64];
    fresh(WF_PLAYERS);
    for (int i = 1; i <= WF_PLAYERS; i++) S.man[i].cmd.buttons = WF_USE | WF_HOME << WF_SPAWN_SHIFT;
    tick(200);
    uint32_t told[WF_PLAYERS + 1] = { 0 }, rng = 5, worst = 0;
    int biggest = 0;
    for (int i = 2; i <= WF_PLAYERS; i++) put(i, (float)((i * 373) % 2200) - 1100.0f, (float)((i * 911) % 2200) - 1100.0f);
    for (int k = 0; k < 400; k++) {
        tick(3);
        int len = wf_pack(&S, 1, buf, SP_MAX_SNAPSHOT);
        if (len > biggest) biggest = len;
        CHECK(len > 0 && wf_unpack(buf, len, &n));
        CHECK(wf_seen_take(&seen, 1, buf, len, now, fresh_ev) >= 0);
        for (int j = 0; j < n.men; j++) {
            const WfManNews *m = &n.man[j];
            const WfSoldier *r = &S.man[m->id];
            told[m->id] = now;
            CHECK(fabsf(m->pos[0] - r->pos[0]) < 0.03f && fabsf(m->pos[1] - r->pos[1]) < 0.03f && fabsf(m->pos[2] - r->pos[2]) < 0.03f);
        }
        if (k > 40) for (int i = 2; i <= WF_PLAYERS; i++) if (S.man[i].alive && S.man[i].ride < 0 && now - told[i] > worst) worst = now - told[i];
    }
    printf("packets: up to %d bytes; of 79 men spread over the field nobody goes unmentioned for more than %u ms\n", biggest, worst);
    CHECK(biggest <= SP_MAX_SNAPSHOT && worst < 700);
    /* garbage in: refused or read, never believed past its end */
    int len = wf_pack(&S, 1, buf, SP_MAX_SNAPSHOT), took = 0;
    for (int k = 0; k < 60000; k++) {
        uint8_t bad[SP_MAX_SNAPSHOT + 64];
        int cut = len;
        memcpy(bad, buf, (size_t)len);
        for (int j = 0; j < 1 + k % 6; j++) { rng = rng * 1664525u + 1013904223u; bad[(rng >> 8) % (uint32_t)len] = (uint8_t)(rng >> 3); }
        if (k % 3 == 0) { rng = rng * 1664525u + 1013904223u; cut = (int)((rng >> 8) % (uint32_t)(len + 1)); }
        uint8_t *tight = (uint8_t *)malloc((size_t)cut + 1);            /* exactly as long as it says, for the sanitizer */
        memcpy(tight, bad, (size_t)cut);
        took += wf_seen_take(&seen, 1, tight, cut, now, fresh_ev) >= 0;
        free(tight);
    }
    printf("packets: 60000 damaged ones, %d still made sense\n", took);
}
static void war(void) {
    static SpServer s;
    static SpBots b;
    SpArgs a;
    memset(&a, 0, sizeof a);
    sp_arg_set(&a, "quiet", "1");
    CHECK(sp_net_init());
    CHECK(sp_server_open(&s, &WARFORGE, &a, "127.0.0.1", 0));
    CHECK(sp_bots_open(&b, &WARFORGE, "127.0.0.1", sp_sock_port(s.sock), WF_PLAYERS));
    const WfSim *w = (const WfSim *)s.sim;
    uint32_t clock = 1, seq = 0;
    int by[WF_OUTSIDE + 1] = { 0 }, kills = 0, flown = 0, driven = 0, caught = 0, n[2] = { 0, 0 };
    for (int i = 0; i < 3 * 60 * 1000 / 16; i++) {
        sp_bots_pump(&b, clock += 16);
        sp_server_step(&s);
        for (; seq != w->ev_seq; seq++) { const WfEvent *e = &w->ev[seq % WF_EVENTS]; if (e->type == WF_EV_KILL && e->a) { by[e->w]++; kills++; } if (e->type == WF_EV_FLAG && e->b >= 0) caught++; }
        for (int k = 0; k < WF_PADS; k++) { const WfVehicle *v = &w->car[k]; if (v->live && v->crew[0]) { if (v->kind >= WF_PLANE && !v->landed) flown++; else driven++; } }
        for (int k = 1; k <= WF_PLAYERS; k++) if (w->man[k].alive) for (int j = 0; j < 3; j++) if (!isfinite(w->man[k].pos[j]) || fabsf(w->man[k].pos[j]) > 2500.0f) { CHECK(!"somebody left the world"); return; }
    }
    for (int k = 1; k <= WF_PLAYERS; k++) n[w->man[k].team] += w->man[k].present;
    printf("war: %d on %d, 3 minutes, %d kills (rifle %d, machine gun %d, cannon %d, rockets %d), %d flags taken, tickets %d - %d\n", n[0], n[1], kills, by[WF_RIFLE], by[WF_MG], by[WF_CANNON], by[WF_ROCKET] + by[WF_POD], caught, w->tickets[0], w->tickets[1]);
    CHECK(n[0] == 40 && n[1] == 40 && kills > 20 && caught >= 4 && flown > 2000 && driven > 10000);
    sp_bots_close(&b);
    sp_server_close(&s);
}
int main(void) {
    machines();
    men_and_flags();
    packets();
    war();
    printf(fails ? "warforge_test: %d FAILED\n" : "warforge_test OK\n", fails);
    return fails != 0;
}
