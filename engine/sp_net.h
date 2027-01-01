/* sp_net.h -- datagrams, clocks, and a client's end of a session. One wire for people and bots.
 *
 *   CONNECT (protocol, nonce) ->          <- WELCOME (session token, player id)   or   REJECT (why)
 *   CMD (token, seq, SpCmd)   ->          <- STATE (token, tick, the game's snapshot)
 *   BYE (token)              <->
 *
 * A seat is taken only when a CMD comes back with the token, so a forged source address cannot fill the server or aim its
 * snapshots at someone else. Every packet is complete in itself: a lost one costs nothing but its moment.
 * Plain UDP, little-endian, not encrypted, and there are no accounts here. */
#ifndef SP_NET_H
#define SP_NET_H
#include <stdint.h>
#include "sp_game.h"

enum { SP_CONNECT = 1, SP_WELCOME, SP_REJECT, SP_CMD, SP_STATE, SP_BYE };

#pragma pack(push, 1)
typedef struct { uint8_t magic[2]; uint8_t type; uint8_t player; uint32_t token; uint32_t seq; } SpHdr;
typedef struct { SpHdr h; float fwd, str; uint32_t buttons; } SpCmdPacket;
typedef struct { SpHdr h; char why[48]; } SpRejectPacket;
#pragma pack(pop)

typedef struct { uint32_t ip; uint16_t port; } SpAddr;                 /* network byte order */
typedef intptr_t SpSock;
#define SP_NO_SOCK ((SpSock)-1)
#define SP_PACKET_MAX ((int)sizeof(SpHdr) + SP_MAX_SNAPSHOT)

int sp_net_init(void);
SpSock sp_sock_open(const char *bind_ip, int port);                    /* NULL = any; port 0 = the system picks */
int sp_sock_port(SpSock s);
void sp_sock_close(SpSock s);
int sp_sock_recv(SpSock s, void *buf, int cap, SpAddr *from);          /* never blocks; <= 0 = nothing */
void sp_sock_send(SpSock s, const void *buf, int len, SpAddr to);
int sp_resolve(const char *host, int port, SpAddr *out);

uint32_t sp_now_ms(void);
int64_t sp_now_us(void);
void sp_sleep_us(int64_t us);
uint32_t sp_random(void);                                              /* from the operating system; never 0 */

uint32_t sp_protocol(const SpGame *g);                                 /* name + version + this wire */
void sp_hdr(SpHdr *h, int type, int player, uint32_t token, uint32_t seq);
int sp_hdr_ok(const void *buf, int len);
SpCmd sp_cmd_clean(float fwd, float str, uint32_t buttons);

typedef enum { SP_LINK_OFF, SP_LINK_CONNECTING, SP_LINK_UP, SP_LINK_REFUSED, SP_LINK_LOST } SpLinkState;
typedef struct {
    const SpGame *game;
    SpSock sock;
    SpAddr server;
    SpLinkState state;
    int player;
    uint32_t token, nonce, seq, last_tick, last_rx, last_try;
    int began, got_state;
    char why[48];
} SpLink;
typedef void (*SpSnapshotFn)(void *user, int player, const uint8_t *buf, int len);

int sp_link_open(SpLink *l, const SpGame *g, const char *host, int port);
void sp_link_pump(SpLink *l, uint32_t now_ms, SpSnapshotFn fn, void *user);   /* reads, connects, notices silence */
void sp_link_send(SpLink *l, const SpCmd *cmd);
void sp_link_close(SpLink *l);
#endif
