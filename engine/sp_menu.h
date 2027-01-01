/* sp_menu.h -- a list of choices, by keyboard or pad. The last row is the button that goes. */
#ifndef SP_MENU_H
#define SP_MENU_H
#include "sp_draw.h"
#include "sp_game.h"
#include "sp_input.h"

typedef struct { int row, stick_was; } SpMenu;
typedef struct { const char *label, *value; } SpMenuRow;      /* value NULL: the button */

/* Moves the cursor. Returns 1 = go, -1 = back out, 0 = still choosing; *dir is -1 or 1 when the row's value should change. */
int sp_menu_step(SpMenu *m, const SpInput *in, int rows, int *dir);
void sp_menu_draw(const SpMenu *m, const char *title, const SpMenuRow *rows, int n, const char *blurb, SpColor accent, uint32_t now_ms);
#endif
