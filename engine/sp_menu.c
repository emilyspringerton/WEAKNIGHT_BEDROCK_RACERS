#include "sp_menu.h"
#include <math.h>
#include <stdio.h>

int sp_menu_step(SpMenu *m, const SpInput *in, int rows, int *dir) {
    int stick = in->ly < -0.6f ? 1 : (in->ly > 0.6f ? 2 : (in->lx < -0.6f ? 3 : (in->lx > 0.6f ? 4 : 0)));
    int tap = stick != m->stick_was ? stick : 0;
    m->stick_was = stick;
    *dir = 0;
    if (in->hit[SP_KEY_UP] || in->hit['W'] || (in->pad_hit & SP_PAD_UP) || tap == 1) m->row = (m->row + rows - 1) % rows;
    if (in->hit[SP_KEY_DOWN] || in->hit['S'] || (in->pad_hit & SP_PAD_DOWN) || tap == 2) m->row = (m->row + 1) % rows;
    if (in->hit[SP_KEY_LEFT] || in->hit['A'] || (in->pad_hit & SP_PAD_LEFT) || tap == 3) *dir = -1;
    if (in->hit[SP_KEY_RIGHT] || in->hit['D'] || (in->pad_hit & SP_PAD_RIGHT) || tap == 4) *dir = 1;
    if (in->hit[SP_KEY_ESC] || (in->pad_hit & SP_PAD_B)) return -1;
    return in->hit[SP_KEY_ENTER] || (in->pad_hit & SP_PAD_A) || (m->row == rows - 1 && in->hit[SP_KEY_SPACE]);
}
void sp_menu_draw(const SpMenu *m, const char *title, const SpMenuRow *rows, int n, const char *blurb, SpColor accent, uint32_t now) {
    float tall = 148.0f + 58.0f * (float)n, top = 360.0f + tall * 0.5f + 10.0f;
    char b[96];
    SpColor hot = accent;
    hot.a = 0.95f;
    sp_rect(330, top - tall, 620, tall, sp_rgba(0.02f, 0.03f, 0.08f, 0.82f));
    sp_rect(330, top - 50, 620, 50, hot);
    sp_label_c(title, 640, top - 13, 4.0f, sp_rgb(1, 1, 1));
    for (int r = 0; r < n; r++) {
        float y = top - 100.0f - (float)r * 58.0f;
        int sel = r == m->row;
        hot.a = 0.18f + 0.06f * sinf((float)now * 0.006f);
        if (sel) sp_rect(350, y - 24, 580, 46, hot);
        if (rows[r].value) { sp_label(rows[r].label, 380, y + 6, 2.6f, sp_rgb(0.7f, 0.75f, 0.85f)); snprintf(b, sizeof b, "<  %s  >", rows[r].value); }
        else snprintf(b, sizeof b, "%s", rows[r].label);
        sp_label_c(b, rows[r].value ? 720.0f : 640.0f, y + 6, rows[r].value ? 2.6f : 3.4f, sel ? sp_rgb(1.0f, 0.85f, 0.3f) : sp_rgb(0.9f, 0.9f, 0.9f));
    }
    sp_label_c(blurb, 640, top - tall + 56, 1.9f, sp_rgb(0.75f, 0.8f, 0.9f));
    sp_label_c("ARROWS CHOOSE   ENTER START   ESC QUIT   F11 FULL SCREEN", 640, top - tall + 24, 1.6f, sp_rgb(0.6f, 0.65f, 0.75f));
}
