#ifdef _WIN32
#define _CRT_RAND_S
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sp_net.h"

int sp_net_init(void) {
#ifdef _WIN32
    WSADATA w;
    return WSAStartup(MAKEWORD(2, 2), &w) == 0;
#else
    return 1;
#endif
}
void sp_sock_close(SpSock s) {
    if (s == SP_NO_SOCK) return;
#ifdef _WIN32
    closesocket((SOCKET)s);
#else
    close((int)s);
#endif
}
SpSock sp_sock_open(const char *bind_ip, int port) {
#ifdef _WIN32
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == INVALID_SOCKET) return SP_NO_SOCK;
    u_long nb = 1;
    ioctlsocket(s, FIONBIO, &nb);
    /* without this a peer that has gone turns every later recv into an error */
    BOOL off = FALSE; DWORD got = 0;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, NULL, 0, &got, NULL, NULL);
#else
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return SP_NO_SOCK;
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = bind_ip ? inet_addr(bind_ip) : htonl(INADDR_ANY);
    int room = 1 << 20;                                                /* a full house all talking in the same millisecond */
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&room, sizeof room);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0) { sp_sock_close((SpSock)s); return SP_NO_SOCK; }
    return (SpSock)s;
}
int sp_sock_port(SpSock s) {
    struct sockaddr_in a;
    socklen_t n = sizeof a;
    memset(&a, 0, sizeof a);
#ifdef _WIN32
    if (getsockname((SOCKET)s, (struct sockaddr *)&a, &n) != 0) return 0;
#else
    if (getsockname((int)s, (struct sockaddr *)&a, &n) != 0) return 0;
#endif
    return ntohs(a.sin_port);
}
int sp_sock_recv(SpSock s, void *buf, int cap, SpAddr *from) {
    struct sockaddr_in a;
    socklen_t n = sizeof a;
#ifdef _WIN32
    int got = recvfrom((SOCKET)s, (char *)buf, cap, 0, (struct sockaddr *)&a, &n);
#else
    int got = (int)recvfrom((int)s, buf, (size_t)cap, 0, (struct sockaddr *)&a, &n);
#endif
    if (got > 0) { from->ip = a.sin_addr.s_addr; from->port = a.sin_port; }
    return got;
}
void sp_sock_send(SpSock s, const void *buf, int len, SpAddr to) {
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = to.ip; a.sin_port = to.port;
#ifdef _WIN32
    sendto((SOCKET)s, (const char *)buf, len, 0, (struct sockaddr *)&a, sizeof a);
#else
    if (sendto((int)s, buf, (size_t)len, 0, (struct sockaddr *)&a, sizeof a) < 0) { /* lost, like any datagram */ }
#endif
}
int sp_resolve(const char *host, int port, SpAddr *out) {
    struct addrinfo hint, *res = NULL;
    memset(&hint, 0, sizeof hint);
    hint.ai_family = AF_INET; hint.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hint, &res) != 0 || !res) return 0;
    out->ip = ((struct sockaddr_in *)(void *)res->ai_addr)->sin_addr.s_addr;
    out->port = htons((uint16_t)port);
    freeaddrinfo(res);
    return 1;
}

int64_t sp_now_us(void) {
#ifdef _WIN32
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (int64_t)(c.QuadPart / f.QuadPart * 1000000 + c.QuadPart % f.QuadPart * 1000000 / f.QuadPart);
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
#endif
}
uint32_t sp_now_ms(void) { return (uint32_t)(sp_now_us() / 1000); }
void sp_sleep_us(int64_t us) {
    if (us <= 0) return;
#ifdef _WIN32
    Sleep((DWORD)((us + 999) / 1000));
#else
    struct timespec t = { (time_t)(us / 1000000), (long)(us % 1000000) * 1000 };
    nanosleep(&t, NULL);
#endif
}
uint32_t sp_random(void) {
    uint32_t v = 0;
#ifdef _WIN32
    unsigned int r = 0;
    if (rand_s(&r) == 0) v = r;
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (f) { if (fread(&v, sizeof v, 1, f) != 1) v = 0; fclose(f); }
#endif
    if (!v) v = (uint32_t)sp_now_us() * 2654435761u | 1u;
    return v;
}

uint32_t sp_protocol(const SpGame *g) {
    uint32_t h = 2166136261u;
    for (const char *p = g->name; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    h = (h ^ g->version) * 16777619u;
    return (h ^ 2u /* this wire */) * 16777619u;
}
void sp_hdr(SpHdr *h, int type, int player, uint32_t token, uint32_t seq) {
    h->magic[0] = 'S'; h->magic[1] = 'P';
    h->type = (uint8_t)type; h->player = (uint8_t)player; h->token = token; h->seq = seq;
}
int sp_hdr_ok(const void *buf, int len) {
    const SpHdr *h = (const SpHdr *)buf;
    return len >= (int)sizeof(SpHdr) && h->magic[0] == 'S' && h->magic[1] == 'P';
}
static float clean_axis(float v) { return !isfinite(v) ? 0.0f : (v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v)); }
SpCmd sp_cmd_clean(SpCmd c) {
    c.fwd = clean_axis(c.fwd); c.str = clean_axis(c.str);
    c.aim_x = clean_axis(c.aim_x); c.aim_y = clean_axis(c.aim_y);
    return c;
}

/* ---- a client's end ---- */
int sp_link_open(SpLink *l, const SpGame *g, const char *host, int port) {
    memset(l, 0, sizeof *l);
    l->game = g;
    l->sock = SP_NO_SOCK;
    if (!sp_resolve(host, port, &l->server)) { snprintf(l->why, sizeof l->why, "CANNOT FIND THAT HOST"); l->state = SP_LINK_REFUSED; return 0; }
    l->sock = sp_sock_open(NULL, 0);
    if (l->sock == SP_NO_SOCK) { snprintf(l->why, sizeof l->why, "NO NETWORK"); l->state = SP_LINK_REFUSED; return 0; }
    l->nonce = sp_random();
    l->state = SP_LINK_CONNECTING;
    return 1;
}
void sp_link_send(SpLink *l, const SpCmd *cmd) {
    if (l->state != SP_LINK_UP) return;
    SpCmdPacket p;
    sp_hdr(&p.h, SP_CMD, l->player, l->token, ++l->seq);
    p.fwd = cmd->fwd; p.str = cmd->str; p.aim_x = cmd->aim_x; p.aim_y = cmd->aim_y; p.buttons = cmd->buttons;
    sp_sock_send(l->sock, &p, sizeof p, l->server);
}
void sp_link_pump(SpLink *l, uint32_t now, SpSnapshotFn fn, void *user) {
    if (l->state != SP_LINK_CONNECTING && l->state != SP_LINK_UP) return;
    int first = !l->began;
    if (first) { l->began = 1; l->last_rx = now; }
    if (l->state == SP_LINK_CONNECTING && (first || sp_since(now, l->last_try) >= 400)) {
        SpHdr h;
        sp_hdr(&h, SP_CONNECT, 0, sp_protocol(l->game), l->nonce);
        sp_sock_send(l->sock, &h, sizeof h, l->server);
        l->last_try = now;
    }
    uint8_t buf[SP_PACKET_MAX + 1];
    SpAddr from;
    int n;
    while ((n = sp_sock_recv(l->sock, buf, sizeof buf, &from)) > 0) {
        if (from.ip != l->server.ip || from.port != l->server.port || !sp_hdr_ok(buf, n) || n > SP_PACKET_MAX) continue;
        SpHdr h;
        memcpy(&h, buf, sizeof h);
        if (h.type == SP_WELCOME && l->state == SP_LINK_CONNECTING && h.seq == l->nonce) {
            l->token = h.token; l->player = h.player; l->state = SP_LINK_UP; l->last_rx = l->up_ms = now;
            SpCmd idle = { 0, 0, 0, 0, 0 };
            sp_link_send(l, &idle);                                    /* the token, back: now the seat is ours */
        } else if (h.type == SP_REJECT && (h.seq == l->nonce || (l->state == SP_LINK_UP && h.token == l->token)) && n >= (int)sizeof(SpRejectPacket)) {
            memcpy(l->why, buf + sizeof h, sizeof l->why);
            l->why[sizeof l->why - 1] = 0;
            l->state = SP_LINK_REFUSED;
            return;
        } else if (h.type == SP_STATE && l->state == SP_LINK_UP && h.token == l->token) {
            if (l->got_state && (int32_t)(h.seq - l->last_tick) <= 0) continue;   /* late or twice */
            l->got_state = 1; l->last_tick = h.seq; l->last_rx = now;
            l->player = h.player;
            if (fn) fn(user, l->player, buf + sizeof h, n - (int)sizeof h);
        } else if (h.type == SP_BYE && l->state == SP_LINK_UP && h.token == l->token) {
            snprintf(l->why, sizeof l->why, "THE SERVER CLOSED");
            l->state = SP_LINK_LOST;
            return;
        }
    }
    /* welcomed, then nothing: the server was swamped and forgot us before the token came back. Ask again. */
    if (l->state == SP_LINK_UP && !l->got_state && sp_since(now, l->up_ms) > 1000) l->state = SP_LINK_CONNECTING;
    if (sp_since(now, l->last_rx) > 5000) {
        snprintf(l->why, sizeof l->why, l->state == SP_LINK_UP ? "LOST THE SERVER" : "NO ANSWER FROM THE SERVER");
        l->state = l->state == SP_LINK_UP ? SP_LINK_LOST : SP_LINK_REFUSED;
    }
}
void sp_link_close(SpLink *l) {
    if (l->state == SP_LINK_UP) {
        SpHdr h;
        sp_hdr(&h, SP_BYE, l->player, l->token, 0);
        sp_sock_send(l->sock, &h, sizeof h, l->server);
    }
    sp_sock_close(l->sock);
    l->sock = SP_NO_SOCK;
    l->state = SP_LINK_OFF;
}
