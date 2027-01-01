#include "sp_draw.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "sp_font.h"

static void color(SpColor c) { glColor4f(c.r, c.g, c.b, c.a); }

static SpCamera g_cam;
static float g_right[3], g_up[3], g_fwd[3], g_aspect = 1.0f;

static void perspective(float fov, float aspect, float zn, float zf) {
    float f = 1.0f / tanf(fov * 0.00872664626f);
    float m[16] = { f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (zf + zn) / (zn - zf), -1, 0, 0, 2 * zf * zn / (zn - zf), 0 };
    glLoadMatrixf(m);
}
static void look_at(const float e[3], const float a[3]) {
    float f[3] = { a[0] - e[0], a[1] - e[1], a[2] - e[2] };
    float n = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (n < 1e-5f) { f[2] = -1.0f; n = 1.0f; }
    f[0] /= n; f[1] /= n; f[2] /= n;
    float s[3] = { -f[2], 0.0f, f[0] };                    /* f x up */
    n = sqrtf(s[0] * s[0] + s[2] * s[2]);
    if (n < 1e-5f) { s[0] = 1.0f; s[2] = 0.0f; n = 1.0f; }
    s[0] /= n; s[2] /= n;
    float u[3] = { s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0] };
    memcpy(g_right, s, sizeof g_right); memcpy(g_up, u, sizeof g_up); memcpy(g_fwd, f, sizeof g_fwd);
    float m[16] = { s[0], u[0], -f[0], 0, s[1], u[1], -f[1], 0, s[2], u[2], -f[2], 0, 0, 0, 0, 1 };
    glLoadMatrixf(m);
    glTranslatef(-e[0], -e[1], -e[2]);
}
static void gradient(float y0, float y1, SpColor lo, SpColor hi) {
    glBegin(GL_QUADS);
    color(lo); glVertex2f(-1, y0); glVertex2f(1, y0);
    color(hi); glVertex2f(1, y1); glVertex2f(-1, y1);
    glEnd();
}

void sp_draw_begin(const SpCamera *cam, int w, int h) {
    if (h < 1) h = 1;
    g_cam = *cam;
    g_aspect = (float)w / (float)h;
    glViewport(0, 0, w, h);
    glClearColor(cam->sky_low.r, cam->sky_low.g, cam->sky_low.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_FOG); glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    /* the horizon line is where the camera's pitch puts it */
    float dx = cam->aim[0] - cam->eye[0], dy = cam->aim[1] - cam->eye[1], dz = cam->aim[2] - cam->eye[2];
    float flat = sqrtf(dx * dx + dz * dz);
    float hy = -(dy / (flat > 0.01f ? flat : 0.01f)) / tanf(cam->fov_deg * 0.00872664626f);
    gradient(hy, hy + 1.6f, cam->sky_low, cam->sky_top);
    if (hy + 1.6f < 1.0f) gradient(hy + 1.6f, 1.0f, cam->sky_top, cam->sky_top);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); perspective(cam->fov_deg, (float)w / (float)h, cam->near_plane, cam->far_plane);
    glMatrixMode(GL_MODELVIEW); look_at(cam->eye, cam->aim);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    float fog[4] = { cam->sky_low.r, cam->sky_low.g, cam->sky_low.b, 1.0f };
    glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fog);
    glFogf(GL_FOG_START, cam->fog_near); glFogf(GL_FOG_END, cam->fog_far);
    glEnable(GL_FOG);
}
void sp_draw_hud_begin(int w, int h) {
    if (h < 1) h = 1;
    float half = 360.0f * (float)w / (float)h, tall = 360.0f;
    if (half < 640.0f) { tall *= 640.0f / half; half = 640.0f; }       /* a narrow window shows all of it, smaller */
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(640.0f - half, 640.0f + half, 360.0f - tall, 360.0f + tall, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}
void sp_draw_hud_end(void) { glDisable(GL_BLEND); }

void sp_push(void) { glPushMatrix(); }
void sp_pop(void) { glPopMatrix(); }
void sp_translate(float x, float y, float z) { glTranslatef(x, y, z); }
void sp_rotate(float d, float x, float y, float z) { glRotatef(d, x, y, z); }

void sp_box3(float cx, float cy, float cz, float w, float h, float d, SpColor c) {
    static const float shade[6] = { 0.85f, 0.55f, 0.65f, 0.72f, 1.0f, 0.35f };
    static const signed char f[6][4][3] = {
        { { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 } }, { { -1, -1, -1 }, { -1, 1, -1 }, { 1, 1, -1 }, { 1, -1, -1 } },
        { { -1, -1, -1 }, { -1, -1, 1 }, { -1, 1, 1 }, { -1, 1, -1 } }, { { 1, -1, -1 }, { 1, 1, -1 }, { 1, 1, 1 }, { 1, -1, 1 } },
        { { -1, 1, 1 }, { 1, 1, 1 }, { 1, 1, -1 }, { -1, 1, -1 } }, { { -1, -1, 1 }, { -1, -1, -1 }, { 1, -1, -1 }, { 1, -1, 1 } } };
    glBegin(GL_QUADS);
    for (int i = 0; i < 6; i++) {
        color(sp_shade(c, shade[i]));
        for (int k = 0; k < 4; k++) glVertex3f(cx + f[i][k][0] * w * 0.5f, cy + f[i][k][1] * h * 0.5f, cz + f[i][k][2] * d * 0.5f);
    }
    glEnd();
}
void sp_quad3(const float v[12], SpColor c) {
    color(c);
    glBegin(GL_QUADS);
    for (int i = 0; i < 4; i++) glVertex3fv(v + i * 3);
    glEnd();
}
void sp_glow3(const float v[12], SpColor c) {
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    sp_quad3(v, c);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}
void sp_decal(int layer) {
    if (layer > 0) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f * (float)layer, -4.0f * (float)layer); }
    else glDisable(GL_POLYGON_OFFSET_FILL);
}
void sp_line3(const float a[3], const float b[3], float width, SpColor c) {
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    glLineWidth(width);
    color(c);
    glBegin(GL_LINES); glVertex3fv(a); glVertex3fv(b); glEnd();
    glLineWidth(1.0f);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}
void sp_puff(float x, float y, float z, float size, SpColor c, int glow) {
    static const float k[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, glow ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    color(c);
    glBegin(GL_QUADS);
    for (int i = 0; i < 4; i++) {
        float r = k[i][0] * size * 0.5f, u = k[i][1] * size * 0.5f;
        glVertex3f(x + g_right[0] * r + g_up[0] * u, y + g_right[1] * r + g_up[1] * u, z + g_right[2] * r + g_up[2] * u);
    }
    glEnd();
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}
void sp_overlay3(float fov) {
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_FOG);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); perspective(fov, g_aspect, 0.05f, 50.0f);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}
int sp_project(float x, float y, float z, float *hx, float *hy) {
    float d[3] = { x - g_cam.eye[0], y - g_cam.eye[1], z - g_cam.eye[2] };
    float depth = d[0] * g_fwd[0] + d[1] * g_fwd[1] + d[2] * g_fwd[2];
    if (depth < 0.1f) return 0;
    float r = d[0] * g_right[0] + d[1] * g_right[1] + d[2] * g_right[2], u = d[0] * g_up[0] + d[1] * g_up[1] + d[2] * g_up[2];
    float k = (g_aspect < 640.0f / 360.0f ? 640.0f / g_aspect : 360.0f) / (tanf(g_cam.fov_deg * 0.00872664626f) * depth);
    *hx = 640.0f + r * k;
    *hy = 360.0f + u * k;
    return 1;
}
void sp_ground(const SpTerrain *t, float step, SpGroundColor fn, void *user) {
    if (!t->heights || step <= 0.0f) return;
    int nx = (int)((float)(t->width - 1) * t->cell_size / step), nz = (int)((float)(t->height - 1) * t->cell_size / step);
    for (int iz = 0; iz < nz; iz++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int ix = 0; ix <= nx; ix++) for (int k = 1; k >= 0; k--) {
            float x = t->origin_x + ix * step, z = t->origin_z + (iz + k) * step, h = sp_terrain_sample(t, x, z);
            /* a low sun from the south-west */
            float sx = sp_terrain_sample(t, x - step, z) - sp_terrain_sample(t, x + step, z);
            float sz = sp_terrain_sample(t, x, z - step) - sp_terrain_sample(t, x, z + step);
            float l = 0.86f + (sx * -0.5f + sz * 0.6f) / (2.0f * step) * 0.9f;
            color(sp_shade(fn(user, x, z, h), l < 0.45f ? 0.45f : (l > 1.2f ? 1.2f : l)));
            glVertex3f(x, h, z);
        }
        glEnd();
    }
}

int sp_mesh_begin(void) { int m = (int)glGenLists(1); glNewList((GLuint)m, GL_COMPILE); return m; }
void sp_mesh_end(void) { glEndList(); }
void sp_mesh_draw(int m) { if (m) glCallList((GLuint)m); }
void sp_mesh_free(int m) { if (m) glDeleteLists((GLuint)m, 1); }

void sp_text(const char *s, float x, float y, float size, SpColor c) {
    color(c);
    glBegin(GL_QUADS);
    for (; *s; s++, x += size * 6.0f) {
        unsigned ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) continue;
        for (int row = 0; row < 7; row++) for (int col = 0; col < 5; col++) {
            int run = 0;
            while (col + run < 5 && (k_font[ch - 32][row] & (16 >> (col + run)))) run++;
            if (!run) continue;
            float x0 = x + col * size, x1 = x0 + run * size, y0 = y - row * size, y1 = y0 + size;
            glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1);
            col += run;
        }
    }
    glEnd();
}
float sp_text_w(const char *s, float size) { return (float)strlen(s) * 6.0f * size; }
void sp_label(const char *s, float x, float y, float size, SpColor c) {
    sp_text(s, x + size * 0.7f, y - size * 0.7f, size, sp_rgba(0, 0, 0, c.a));
    sp_text(s, x, y, size, c);
}
void sp_label_c(const char *s, float cx, float y, float size, SpColor c) { sp_label(s, cx - sp_text_w(s, size) * 0.5f, y, size, c); }
void sp_rect(float x, float y, float w, float h, SpColor c) {
    color(c);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
void sp_tri(const float xy[6], SpColor c) {
    color(c);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 3; i++) glVertex2fv(xy + i * 2);
    glEnd();
}
void sp_loop(const float *xy, int n, float width, SpColor c) {
    color(c);
    glLineWidth(width);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < n; i++) glVertex2fv(xy + i * 2);
    glEnd();
    glLineWidth(1.0f);
}

int sp_screenshot(const char *path, int w, int h) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 24, SDL_PIXELFORMAT_RGB24);
    unsigned char *px = (unsigned char *)malloc((size_t)w * (size_t)h * 3);
    int ok = 0;
    if (s && px) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px);
        for (int y = 0; y < h; y++) memcpy((unsigned char *)s->pixels + y * s->pitch, px + (size_t)(h - 1 - y) * (size_t)w * 3, (size_t)w * 3);
        ok = SDL_SaveBMP(s, path) == 0;
    }
    free(px);
    if (s) SDL_FreeSurface(s);
    return ok;
}
