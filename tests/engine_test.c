/* engine_test.c -- the engine with a game that is not a racer. TAG: everyone is a dot on a line, whoever is IT walks up to
 * someone and tags them. Forty lines, no cars, no world, no drawing; real UDP on loopback. If this needs changing because
 * Bedrock Racers changed, something leaked through sp_game.h. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/sp_host.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

typedef struct { int here[5], it, tags; float x[5], want[5]; uint32_t last_ms; } Tag;
typedef struct { int32_t it, tags; float x[5]; int32_t here[5]; } TagState;

static Tag *g_tag;      /* peeked at by the test only */
static void *t_create(const SpArgs *a, uint32_t now) { Tag *t = calloc(1, sizeof *t); t->tags = sp_arg_int(a, "tags", 0); t->last_ms = now; return g_tag = t; }
static void t_destroy(void *s) { free(s); g_tag = NULL; }
static void t_join(void *s, int p) { Tag *t = s; t->here[p] = 1; t->x[p] = (float)p * 3.0f; if (!t->it) t->it = p; }
static void t_leave(void *s, int p) { Tag *t = s; t->here[p] = 0; if (t->it == p) for (t->it = 4; t->it && !t->here[t->it]; t->it--) {} }
static void t_command(void *s, int p, const SpCmd *c) { ((Tag *)s)->want[p] = c->fwd; }
static void t_tick(void *s, uint32_t now) {
    Tag *t = s;
    CHECK(now - t->last_ms <= 20);
    t->last_ms = now;
    for (int i = 1; i < 5; i++) if (t->here[i]) t->x[i] += t->want[i] * (i == t->it ? 0.2f : 0.1f);
    for (int i = 1; i < 5; i++) if (t->here[i] && i != t->it && t->it && fabsf(t->x[i] - t->x[t->it]) < 0.3f) { t->x[i] += 3.0f; t->it = i; t->tags++; break; }
}
static int t_snapshot(void *s, int p, uint8_t *out, int cap, uint32_t now) {
    Tag *t = s; TagState st; (void)p; (void)now; (void)cap;
    st.it = t->it; st.tags = t->tags;
    for (int i = 0; i < 5; i++) { st.x[i] = t->x[i]; st.here[i] = t->here[i]; }
    memcpy(out, &st, sizeof st);
    return (int)sizeof st;
}
typedef struct { int me; TagState s; } TagBot;
static void *b_create(int seat) { (void)seat; return calloc(1, sizeof(TagBot)); }
static void b_destroy(void *b) { free(b); }
static void b_snapshot(void *b, int me, const uint8_t *buf, int len) { TagBot *t = b; CHECK(len == (int)sizeof t->s); memcpy(&t->s, buf, sizeof t->s); t->me = me; }
static void b_think(void *b, uint32_t now, SpCmd *c) {
    TagBot *t = b; (void)now;
    if (t->s.it != t->me) return;
    for (int i = 1; i < 5; i++) if (t->s.here[i] && i != t->me) { c->fwd = t->s.x[i] > t->s.x[t->me] ? 9.0f : -9.0f; return; }   /* 9: clamped */
}
static const SpSim SIM = { t_create, t_destroy, t_join, t_leave, t_command, t_tick, t_snapshot };
static const SpBot BOT = { b_create, b_destroy, b_snapshot, b_think };
static const SpGame TAG = { .name = "TAG", .version = 1, .default_port = 0, .max_players = 4, .tick_ms = 10, .snapshot_every = 2, .sim = &SIM, .bot = &BOT };
static const SpGame TAG2 = { .name = "TAG", .version = 2, .default_port = 0, .max_players = 4, .tick_ms = 10, .snapshot_every = 2, .sim = &SIM, .bot = &BOT };

/* and the plainest game there is, for filling every seat */
static void *c_create(const SpArgs *a, uint32_t now) { (void)a; (void)now; return malloc(1); }
static void c_any(void *s, int p) { (void)s; (void)p; }
static void c_command(void *s, int p, const SpCmd *c) { (void)s; (void)p; (void)c; }
static void c_tick(void *s, uint32_t now) { (void)s; (void)now; }
static int c_snapshot(void *s, int p, uint8_t *out, int cap, uint32_t now) { (void)s; (void)p; (void)now; memset(out, 0, (size_t)cap); return cap; }
static void c_bot_snapshot(void *b, int me, const uint8_t *buf, int len) { (void)b; (void)me; (void)buf; (void)len; }
static void c_think(void *b, uint32_t now, SpCmd *c) { (void)b; (void)now; (void)c; }

static SpServer S;
static SpBots B, B2;
static void run(int ms) { for (uint32_t t0 = sp_now_ms(); sp_since(sp_now_ms(), t0) < (uint32_t)ms;) { sp_server_pump(&S); sp_bots_pump(&B, sp_now_ms()); sp_bots_pump(&B2, sp_now_ms()); sp_sleep_us(1000); } }

int main(void) {
    SpArgs a; memset(&a, 0, sizeof a);
    char *argv[] = { "serve", "--tags", "5", "--flag", "--port", "9" };
    sp_args_parse(&a, 6, argv);
    CHECK(sp_arg_int(&a, "tags", 0) == 5 && sp_arg_int(&a, "flag", 0) == 1 && sp_arg_int(&a, "port", 0) == 9 && sp_arg(&a, "nope", NULL) == NULL);
    CHECK(sp_since(5, 6) == 0 && sp_since(6, 5) == 1 && sp_since(3, 0xfffffffeu) == 5);
    SpCmd c = { NAN, -7.0f, INFINITY, 0.5f, 3 };
    c = sp_cmd_clean(c);
    CHECK(c.fwd == 0.0f && c.str == -1.0f && c.aim_x == 0.0f && c.aim_y == 0.5f && c.buttons == 3);

    CHECK(sp_net_init());
    CHECK(sp_server_open(&S, &TAG, &a, "127.0.0.1", 0));
    int port = sp_sock_port(S.sock);
    CHECK(port > 0 && g_tag->tags == 5);                         /* options reach the game */
    CHECK(sp_bots_open(&B, &TAG, "127.0.0.1", port, 3));
    run(1500);
    printf("tag: %d players, %d tags in 1.5 s, tick %u\n", sp_server_players(&S), g_tag->tags - 5, S.tick);
    CHECK(sp_server_players(&S) == 3 && g_tag->tags > 5);        /* the game is being played */
    CHECK(S.tick > 100 && S.tick < 160);                         /* at wall-clock speed */

    /* one seat left, two want it; then a game of another version */
    CHECK(sp_bots_open(&B2, &TAG, "127.0.0.1", port, 2));
    run(300);
    CHECK(sp_server_players(&S) == 4);
    sp_bots_close(&B2);
    run(50);
    CHECK(sp_server_players(&S) == 3);                           /* BYE frees it at once */
    SpLink other;
    CHECK(sp_link_open(&other, &TAG2, "127.0.0.1", port));
    for (int i = 0; i < 30; i++) { sp_link_pump(&other, sp_now_ms(), NULL, NULL); run(5); }
    CHECK(other.state == SP_LINK_REFUSED && strstr(other.why, "VERSION"));
    sp_link_close(&other);

    /* CONNECT without ever answering takes no seat; nor do junk, a guessed token, or half a packet */
    SpSock raw = sp_sock_open("127.0.0.1", 0);
    SpAddr to; CHECK(sp_resolve("127.0.0.1", port, &to));
    SpHdr h; SpCmdPacket p; memset(&p, 0, sizeof p);
    for (uint32_t i = 0; i < 100; i++) { sp_hdr(&h, SP_CONNECT, 0, sp_protocol(&TAG), i + 1); sp_sock_send(raw, &h, sizeof h, to); }
    sp_hdr(&p.h, SP_CMD, 1, 12345, 1);
    sp_sock_send(raw, &p, sizeof p, to);
    sp_sock_send(raw, &p, 13, to);
    sp_sock_send(raw, "junk", 4, to);
    sp_hdr(&h, SP_BYE, 1, 12345, 1); sp_sock_send(raw, &h, sizeof h, to);
    run(100);
    CHECK(sp_server_players(&S) == 3);
    sp_sock_close(raw);

    /* the server goes: everyone is told */
    SpLink l;
    CHECK(sp_link_open(&l, &TAG, "127.0.0.1", port));
    for (int i = 0; i < 60; i++) { sp_link_pump(&l, sp_now_ms(), NULL, NULL); run(5); }
    CHECK(l.state == SP_LINK_UP && l.player == 4 && l.got_state);
    sp_server_close(&S);
    sp_sleep_us(20000);
    sp_link_pump(&l, sp_now_ms(), NULL, NULL);
    CHECK(l.state == SP_LINK_LOST);
    sp_link_close(&l);
    sp_bots_close(&B);
    /* a full house walks in through the door in the same millisecond */
    static const SpSim CROWD_SIM = { c_create, free, c_any, c_any, c_command, c_tick, c_snapshot };
    static const SpBot CROWD_BOT = { b_create, b_destroy, c_bot_snapshot, c_think };
    static const SpGame CROWD = { .name = "CROWD", .version = 1, .max_players = SP_MAX_PLAYERS, .tick_ms = 10, .snapshot_every = 2, .sim = &CROWD_SIM, .bot = &CROWD_BOT };
    CHECK(sp_server_open(&S, &CROWD, &a, "127.0.0.1", 0));
    CHECK(sp_bots_open(&B, &CROWD, "127.0.0.1", sp_sock_port(S.sock), SP_MAX_PLAYERS));
    int t = 0;
    while (sp_server_players(&S) < SP_MAX_PLAYERS && t < 3000) { run(20); t += 20; }
    printf("crowd: %d seated after %d ms\n", sp_server_players(&S), t);
    CHECK(sp_server_players(&S) == SP_MAX_PLAYERS);
    sp_bots_close(&B); sp_server_close(&S);
    printf(fails ? "engine_test: %d FAILED\n" : "engine_test OK\n", fails);
    return fails != 0;
}
