#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sp_host.h"

#define SEAT_TIMEOUT_MS 5000u
#define CMD_STALE_MS 500u            /* a silent player lets go of the controls */

static int same_addr(SpAddr a, SpAddr b) { return a.ip == b.ip && a.port == b.port; }
static uint32_t sim_ms(const SpServer *s) { return SP_SIM_EPOCH_MS + s->tick * (uint32_t)s->game->tick_ms; }

int sp_server_open(SpServer *s, const SpGame *g, const SpArgs *args, const char *bind_ip, int port) {
    memset(s, 0, sizeof *s);
    s->game = g;
    s->sock = sp_sock_open(bind_ip, port);
    if (s->sock == SP_NO_SOCK) return 0;
    s->sim = g->sim->create(args, sim_ms(s));
    if (!s->sim) { sp_sock_close(s->sock); s->sock = SP_NO_SOCK; return 0; }
    return 1;
}
int sp_server_players(const SpServer *s) {
    int n = 0;
    for (int i = 1; i <= s->game->max_players; i++) n += s->seat[i].live;
    return n;
}
static void reject(SpServer *s, SpAddr to, uint32_t token, uint32_t nonce, const char *why) {
    SpRejectPacket p;
    memset(&p, 0, sizeof p);
    sp_hdr(&p.h, SP_REJECT, 0, token, nonce);
    snprintf(p.why, sizeof p.why, "%s", why);
    sp_sock_send(s->sock, &p, sizeof p, to);
}
static void on_connect(SpServer *s, const SpHdr *h, SpAddr from, uint32_t now) {
    if (h->token != sp_protocol(s->game)) { reject(s, from, 0, h->seq, "DIFFERENT GAME OR VERSION"); return; }
    SpSeat *p = NULL, *oldest = &s->pending[0];
    for (int i = 0; i < SP_PENDING && !p; i++) {
        SpSeat *q = &s->pending[i];
        if (q->live && same_addr(q->addr, from) && q->nonce == h->seq) p = q;
        if (!q->live || (oldest->live && (int32_t)(q->heard_ms - oldest->heard_ms) < 0)) oldest = q;
    }
    if (!p) {
        p = oldest;
        memset(p, 0, sizeof *p);
        p->live = 1; p->addr = from; p->nonce = h->seq; p->token = sp_random();
    }
    p->heard_ms = now;
    SpHdr w;
    sp_hdr(&w, SP_WELCOME, 0, p->token, h->seq);
    sp_sock_send(s->sock, &w, sizeof w, from);
}
static int find_seat(SpServer *s, uint32_t token, SpAddr from) {
    for (int i = 1; i <= s->game->max_players; i++)
        if (s->seat[i].live && s->seat[i].token == token && same_addr(s->seat[i].addr, from)) return i;
    return 0;
}
static int take_seat(SpServer *s, uint32_t token, SpAddr from) {
    for (int k = 0; k < SP_PENDING; k++) {
        SpSeat *p = &s->pending[k];
        if (!p->live || p->token != token || !same_addr(p->addr, from)) continue;
        for (int i = 1; i <= s->game->max_players; i++) {
            if (s->seat[i].live) continue;
            s->seat[i] = *p;
            p->live = 0;
            s->game->sim->join(s->sim, i);
            return i;
        }
        reject(s, from, token, p->nonce, "THE SERVER IS FULL");
        p->live = 0;
        return 0;
    }
    return 0;
}
static void free_seat(SpServer *s, int i) {
    s->game->sim->leave(s->sim, i);
    memset(&s->seat[i], 0, sizeof s->seat[i]);
}
static void receive(SpServer *s, uint32_t now) {
    uint8_t buf[256];
    SpAddr from;
    int n;
    for (int budget = 4096; budget > 0 && (n = sp_sock_recv(s->sock, buf, sizeof buf, &from)) > 0; budget--) {
        if (!sp_hdr_ok(buf, n)) continue;
        SpHdr h;
        memcpy(&h, buf, sizeof h);
        if (h.type == SP_CONNECT) { on_connect(s, &h, from, now); continue; }
        if (h.type == SP_BYE) { int i = find_seat(s, h.token, from); if (i) free_seat(s, i); continue; }
        if (h.type != SP_CMD || n != (int)sizeof(SpCmdPacket)) continue;
        int i = find_seat(s, h.token, from);
        int fresh = 0;
        if (!i) { i = take_seat(s, h.token, from); fresh = i != 0; }
        if (!i) continue;
        SpSeat *seat = &s->seat[i];
        seat->heard_ms = now;
        if (!fresh && (int32_t)(h.seq - seat->seq) <= 0) continue;
        SpCmdPacket c;
        memcpy(&c, buf, sizeof c);
        seat->seq = h.seq;
        seat->cmd_ms = now;
        SpCmd cmd = { c.fwd, c.str, c.aim_x, c.aim_y, c.buttons };
        seat->cmd = sp_cmd_clean(cmd);
    }
}
void sp_server_step(SpServer *s) {
    const SpGame *g = s->game;
    uint32_t now = sp_now_ms();
    receive(s, now);
    for (int i = 1; i <= g->max_players; i++) {
        SpSeat *seat = &s->seat[i];
        if (!seat->live) continue;
        if (sp_since(now, seat->heard_ms) > SEAT_TIMEOUT_MS) { free_seat(s, i); continue; }
        if (sp_since(now, seat->cmd_ms) > CMD_STALE_MS) seat->cmd.fwd = seat->cmd.str = 0.0f, seat->cmd.buttons = 0;
        g->sim->command(s->sim, i, &seat->cmd);
    }
    g->sim->tick(s->sim, sim_ms(s));
    s->tick++;
    if (s->tick % (uint32_t)g->snapshot_every) return;
    for (int i = 1; i <= g->max_players; i++) {
        if (!s->seat[i].live) continue;
        uint8_t out[SP_PACKET_MAX];
        int n = g->sim->snapshot(s->sim, i, out + sizeof(SpHdr), SP_MAX_SNAPSHOT, sim_ms(s));
        if (n <= 0 || n > SP_MAX_SNAPSHOT) continue;
        sp_hdr((SpHdr *)(void *)out, SP_STATE, i, s->seat[i].token, s->tick);
        sp_sock_send(s->sock, out, n + (int)sizeof(SpHdr), s->seat[i].addr);
    }
}
/* Ticks are paid for in wall-clock time. Behind: catch up at once. More than 250 ms behind (the machine slept): start the
 * clock over instead of fast-forwarding through it. */
int64_t sp_server_pump(SpServer *s) {
    const int64_t step = (int64_t)s->game->tick_ms * 1000;
    int64_t now = sp_now_us();
    if (!s->next_us || now - s->next_us > 250000) s->next_us = now;
    while (now >= s->next_us) { sp_server_step(s); s->next_us += step; now = sp_now_us(); if (now - s->next_us > 250000) break; }
    return s->next_us - now;
}
void sp_server_close(SpServer *s) {
    for (int i = 1; s->sim && i <= s->game->max_players; i++) {
        if (!s->seat[i].live) continue;
        SpHdr h;
        sp_hdr(&h, SP_BYE, i, s->seat[i].token, 0);
        sp_sock_send(s->sock, &h, sizeof h, s->seat[i].addr);
    }
    if (s->sim) s->game->sim->destroy(s->sim);
    sp_sock_close(s->sock);
    memset(s, 0, sizeof *s);
    s->sock = SP_NO_SOCK;
}

/* ---- bots ---- */
int sp_bots_open(SpBots *bs, const SpGame *g, const char *host, int port, int count) {
    memset(bs, 0, sizeof *bs);
    bs->game = g;
    bs->port = port;
    snprintf(bs->host, sizeof bs->host, "%s", host);
    if (!g->bot) return count == 0;
    if (count > SP_MAX_PLAYERS) count = SP_MAX_PLAYERS;
    for (int i = 0; i < count; i++) {
        SpBotSeat *b = &bs->b[i];
        b->bot = g->bot->create(i + 1);
        bs->count++;
        if (!b->bot || !sp_link_open(&b->link, g, host, port)) return 0;
    }
    return 1;
}
typedef struct { const SpGame *g; void *bot; } BotSnap;
static void bot_snapshot(void *u, int player, const uint8_t *buf, int len) {
    BotSnap *b = (BotSnap *)u;
    b->g->bot->snapshot(b->bot, player, buf, len);
}
void sp_bots_pump(SpBots *bs, uint32_t now) {
    for (int i = 0; i < bs->count; i++) {
        SpBotSeat *b = &bs->b[i];
        BotSnap u = { bs->game, b->bot };
        sp_link_pump(&b->link, now, bot_snapshot, &u);
        if (b->link.state == SP_LINK_LOST || b->link.state == SP_LINK_REFUSED) {       /* the server restarted: try again */
            if (sp_since(now, b->retry_ms) < 2000) continue;
            sp_link_close(&b->link);
            sp_link_open(&b->link, bs->game, bs->host, bs->port);
            b->retry_ms = now;
            continue;
        }
        if (b->link.state != SP_LINK_UP || sp_since(now, b->cmd_ms) < (uint32_t)bs->game->tick_ms) continue;
        b->cmd_ms = now;
        SpCmd cmd = { 0, 0, 0, 0, 0 };
        bs->game->bot->think(b->bot, now, &cmd);
        sp_link_send(&b->link, &cmd);
    }
}
void sp_bots_close(SpBots *bs) {
    for (int i = 0; i < bs->count; i++) {
        sp_link_close(&bs->b[i].link);
        if (bs->b[i].bot) bs->game->bot->destroy(bs->b[i].bot);
    }
    bs->count = 0;
}
