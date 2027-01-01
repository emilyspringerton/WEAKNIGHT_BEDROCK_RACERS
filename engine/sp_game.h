/* sp_game.h -- THE SEAM. Everything the engine knows about a game, and everything a game may ask of the engine's hosts.
 *
 * A game fills in one SpGame and its main() is `return sp_main(&MY_GAME, argc, argv);`. From that the engine gives it a
 * dedicated server, a windowed client, bots that are real network clients, and single player (all three in one process).
 *
 * The three halves never share memory, even in single player. They meet only through bytes:
 *
 *      SpView  --SpCmd-->  SpSim  --snapshot-->  SpView
 *      SpBot   --SpCmd-->  SpSim  --snapshot-->  SpBot
 *
 * so a game that works alone works online, and a bot cannot see anything a player could not.
 *
 * Rules for this file: it says nothing about cars, guns, laps or levels. If a second game would leave a field empty, the
 * field does not belong here. scripts/check_seam.sh enforces both sides of the line. */
#ifndef SP_GAME_H
#define SP_GAME_H

#include <stdint.h>
#include "sp_args.h"

#define SP_MAX_PLAYERS 96        /* ids are 1..max_players; 0 is nobody */
#define SP_MAX_SNAPSHOT 1200     /* one unfragmented datagram */

/* What a player asks for, whatever the device: two sticks and some buttons. The engine clamps the sticks to -1..1 and rejects
 * NaN before a game sees it. What the second stick means is the game's: a pedal, or where you are looking. */
typedef struct {
    float fwd, str;              /* + = forward, + = right */
    float aim_x, aim_y;
    uint32_t buttons;            /* bits are the game's own */
} SpCmd;

/* The authoritative world. Runs on the server, at tick_ms, on a clock that only ticks move. */
typedef struct {
    void *(*create)(const SpArgs *args, uint32_t now_ms);
    void (*destroy)(void *sim);
    void (*join)(void *sim, int player);
    void (*leave)(void *sim, int player);
    void (*command)(void *sim, int player, const SpCmd *cmd);          /* every player, every tick, before tick() */
    void (*tick)(void *sim, uint32_t now_ms);
    int (*snapshot)(void *sim, int player, uint8_t *out, int cap, uint32_t now_ms);   /* bytes written */
} SpSim;

/* A player that is not a person. */
typedef struct {
    void *(*create)(int seat);                                         /* seat: 1, 2, 3.. so a field can vary */
    void (*destroy)(void *bot);
    void (*snapshot)(void *bot, int player, const uint8_t *buf, int len);
    void (*think)(void *bot, uint32_t now_ms, SpCmd *cmd);
} SpBot;

/* milliseconds from `then` to `now`; 0 if `then` is ahead. Clocks wrap and callers hold slightly old ones: never subtract. */
static inline uint32_t sp_since(uint32_t now, uint32_t then) { int32_t d = (int32_t)(now - then); return d > 0 ? (uint32_t)d : 0u; }

struct SpInput;
struct SpCamera;

/* How a menu asks the engine to start playing. */
typedef struct {
    int go;                      /* 1 = start, -1 = quit the program */
    int bots;
    SpArgs args;                 /* handed to SpSim.create */
} SpLaunch;

/* What a person sees and hears. Lives only in the client; draws through sp_draw.h, never through GL. */
typedef struct {
    void *(*create)(void);                                             /* a GL context exists */
    void (*destroy)(void *view);
    void (*menu)(void *view, const struct SpInput *in, uint32_t now_ms, SpLaunch *out);       /* no session: draw + decide */
    void (*session)(void *view, int on);                               /* a session began / ended */
    void (*snapshot)(void *view, int player, const uint8_t *buf, int len, uint32_t now_ms);
    void (*input)(void *view, const struct SpInput *in, SpCmd *cmd);   /* every frame; the latest cmd goes out each tick */
    void (*camera)(void *view, uint32_t now_ms, struct SpCamera *cam);
    void (*world)(void *view, uint32_t now_ms);                        /* 3D */
    void (*hud)(void *view, uint32_t now_ms);                          /* 2D, 1280 x 720, y up */
    void (*mix)(void *view, float *lr, int frames);                    /* audio thread, under sp_audio_lock */
} SpView;

typedef struct {
    const char *name;            /* window title; with version, the handshake: a different game is refused */
    uint32_t version;            /* bump when the snapshot or the buttons change */
    int default_port;
    int max_players;
    int tick_ms;
    int snapshot_every;          /* ticks between snapshots */
    int mouse_look;              /* hide the pointer and read the mouse as motion while playing */
    const SpSim *sim;
    const SpBot *bot;            /* may be NULL */
    const SpView *view;          /* NULL in a headless build */
} SpGame;

int sp_main(const SpGame *game, int argc, char **argv);

#endif
