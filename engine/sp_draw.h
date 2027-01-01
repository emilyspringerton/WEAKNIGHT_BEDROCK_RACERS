/* sp_draw.h -- everything a game draws with. Flat-shaded boxes and quads, a 5x7 font, a camera, a sky. The library under it
 * is the engine's business: a game that includes only this can move to another renderer without noticing. */
#ifndef SP_DRAW_H
#define SP_DRAW_H
#include "sp_terrain.h"

typedef struct { float r, g, b, a; } SpColor;
static inline SpColor sp_rgb(float r, float g, float b) { SpColor c = { r, g, b, 1.0f }; return c; }
static inline SpColor sp_rgba(float r, float g, float b, float a) { SpColor c = { r, g, b, a }; return c; }
static inline SpColor sp_shade(SpColor c, float k) { c.r *= k; c.g *= k; c.b *= k; return c; }

typedef struct SpCamera {
    float eye[3], aim[3], fov_deg;       /* vertical */
    SpColor sky_top, sky_low;            /* the horizon is also the fog */
    float fog_near, fog_far;
    float near_plane, far_plane;
} SpCamera;

/* frame (the engine's client calls these) */
void sp_draw_begin(const SpCamera *cam, int pixel_w, int pixel_h);
void sp_draw_hud_begin(int pixel_w, int pixel_h);        /* 1280 x 720, y up, centred in a wider window */
void sp_draw_hud_end(void);

/* 3D */
void sp_push(void);
void sp_pop(void);
void sp_translate(float x, float y, float z);
void sp_rotate(float deg, float ax, float ay, float az);
void sp_box3(float cx, float cy, float cz, float w, float h, float d, SpColor c);
void sp_quad3(const float v[12], SpColor c);             /* four corners */
void sp_glow3(const float v[12], SpColor c);             /* added to what is behind it, writes no depth */
void sp_decal(int layer);                                /* paint lying on a surface: 1, 2.. on top of each other; 0 = off */
typedef SpColor (*SpGroundColor)(void *user, float x, float z, float height);
void sp_ground(const SpTerrain *t, float step, SpGroundColor color, void *user);

void sp_line3(const float a[3], const float b[3], float width, SpColor c);      /* glows */
void sp_puff(float x, float y, float z, float size, SpColor c, int glow);        /* a square that faces the camera */
void sp_overlay3(float fov_deg);                          /* from here on: in front of everything, x right, y up, -z ahead, from the eye */
int sp_project(float x, float y, float z, float *hud_x, float *hud_y);           /* where the last camera saw it on the HUD; 0 = behind */

/* things that do not move: record once, draw every frame */
int sp_mesh_begin(void);
void sp_mesh_end(void);
void sp_mesh_draw(int mesh);
void sp_mesh_free(int mesh);

/* text: 6 units a letter at size 1; in 3D it lies in the xy plane */
void sp_text(const char *s, float x, float y, float size, SpColor c);
float sp_text_w(const char *s, float size);

/* 2D */
void sp_label(const char *s, float x, float y, float size, SpColor c);          /* with a shadow */
void sp_label_c(const char *s, float cx, float y, float size, SpColor c);
void sp_rect(float x, float y, float w, float h, SpColor c);
void sp_tri(const float xy[6], SpColor c);
void sp_loop(const float *xy, int n, float width, SpColor c);                   /* closed line */

int sp_screenshot(const char *bmp_path, int pixel_w, int pixel_h);
#endif
