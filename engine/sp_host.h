/* sp_host.h -- the server (owns an SpSim, its clock and its seats) and a field of bots. Both are pumped, not threaded, so a
 * dedicated server, a bot process and a single-player client are the same code called from different loops. */
#ifndef SP_HOST_H
#define SP_HOST_H
#include "sp_net.h"

#define SP_PENDING 128
#define SP_SIM_EPOCH_MS 1000u        /* the sim clock starts here, so a game may use 0 for "never" */

typedef struct {
    int live;
    SpAddr addr;
    uint32_t token, nonce, seq, heard_ms, cmd_ms;
    SpCmd cmd;
} SpSeat;

typedef struct {
    const SpGame *game;
    void *sim;
    SpSock sock;
    uint32_t tick;
    int64_t next_us;
    SpSeat seat[SP_MAX_PLAYERS + 1];
    SpSeat pending[SP_PENDING];
} SpServer;

int sp_server_open(SpServer *s, const SpGame *g, const SpArgs *args, const char *bind_ip, int port);
int64_t sp_server_pump(SpServer *s);     /* runs every tick that is due; returns microseconds until the next */
void sp_server_step(SpServer *s);        /* exactly one tick, whatever the time: tests */
int sp_server_players(const SpServer *s);
void sp_server_close(SpServer *s);

typedef struct { SpLink link; void *bot; uint32_t cmd_ms, retry_ms; } SpBotSeat;
typedef struct { const SpGame *game; int count; char host[128]; int port; SpBotSeat b[SP_MAX_PLAYERS]; } SpBots;
int sp_bots_open(SpBots *bs, const SpGame *g, const char *host, int port, int count);
void sp_bots_pump(SpBots *bs, uint32_t now_ms);
void sp_bots_close(SpBots *bs);
#endif
