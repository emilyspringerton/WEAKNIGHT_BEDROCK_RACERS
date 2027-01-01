/* sp_input.h -- this frame's keyboard and pad, without saying whose library read them. */
#ifndef SP_INPUT_H
#define SP_INPUT_H
#include <stdint.h>
#include "sp_game.h"

/* letters and digits are their own ASCII capitals */
enum { SP_KEY_SPACE = 32, SP_KEY_UP = 128, SP_KEY_DOWN, SP_KEY_LEFT, SP_KEY_RIGHT, SP_KEY_ENTER, SP_KEY_ESC,
       SP_KEY_LSHIFT, SP_KEY_LCTRL, SP_KEY_TAB, SP_KEY_COUNT = 160 };
enum { SP_PAD_A = 1, SP_PAD_B = 2, SP_PAD_X = 4, SP_PAD_Y = 8, SP_PAD_LB = 16, SP_PAD_RB = 32, SP_PAD_START = 64,
       SP_PAD_UP = 128, SP_PAD_DOWN = 256, SP_PAD_LEFT = 512, SP_PAD_RIGHT = 1024 };

typedef struct SpInput {
    uint8_t down[SP_KEY_COUNT];          /* held */
    uint8_t hit[SP_KEY_COUNT];           /* went down this frame */
    int pad;                             /* a controller is connected */
    float lx, ly, rx, ry, lt, rt;        /* sticks -1..1 (y down), triggers 0..1 */
    uint32_t pad_down, pad_hit;
    float mouse_x, mouse_y;              /* motion this frame, pixels, y down; only with SpGame.mouse_look */
    int wheel;                           /* notches this frame, + = away */
    uint32_t mouse_down, mouse_hit;      /* 1 left, 2 right, 4 middle */
    const SpCmd *autopilot;              /* NULL, or a bot has your seat (--demo) and this is what it last asked for: show that */
} SpInput;
#endif
