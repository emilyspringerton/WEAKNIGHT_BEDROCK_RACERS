/* race_paint.c -- the cars, and the three places SHANKPIT has too, in boxes and quads (race_paint_lands.c has the others). The car, the gantry and the posts are SHANKPIT's
 * race_client.c; the grounds are painted here, because SHANKPIT's own scene renderer stayed behind. */
#include <math.h>
#include <stdio.h>
#include "race_view.h"
#include "race_scenes.h"
#include "race_paint_lands.h"

#define RAD (3.14159265f / 180.0f)

/* body, stripe; by player id */
const SpColor k_livery[8][2] = {
    { { 0.08f, 0.22f, 0.62f, 1 }, { 0.95f, 0.78f, 0.10f, 1 } },   /* blue/yellow */
    { { 0.85f, 0.12f, 0.10f, 1 }, { 0.95f, 0.95f, 0.95f, 1 } },   /* red/white */
    { { 0.95f, 0.95f, 0.95f, 1 }, { 0.10f, 0.45f, 0.85f, 1 } },   /* white/blue */
    { { 0.10f, 0.10f, 0.12f, 1 }, { 0.95f, 0.45f, 0.05f, 1 } },   /* black/orange */
    { { 0.12f, 0.55f, 0.22f, 1 }, { 0.95f, 0.95f, 0.95f, 1 } },   /* green/white */
    { { 0.95f, 0.55f, 0.05f, 1 }, { 0.10f, 0.10f, 0.12f, 1 } },   /* orange/black */
    { { 0.45f, 0.15f, 0.65f, 1 }, { 0.95f, 0.85f, 0.25f, 1 } },   /* purple/gold */
    { { 0.80f, 0.80f, 0.20f, 1 }, { 0.10f, 0.25f, 0.65f, 1 } },   /* yellow/blue */
};

/* ---- the car: the nose is +z, +x is its left ---- */
void race_paint_car(const CarPose *p, const RaceCarState *row, int mine, int marker, int night, uint32_t now) {
    const SpColor paint = k_livery[row->player & 7][0], stripe = k_livery[row->player & 7][1];
    const int braking = (row->flags & RACE_CARF_BRAKING) != 0;
    sp_push();
    sp_translate(p->x, p->y + 0.2f, p->z);
    sp_rotate(180.0f + p->yaw, 0, 1, 0);
    sp_rotate(p->roll, 0, 0, 1);
    sp_rotate(-p->pitch, 1, 0, 0);
    /* wheels (front pair steers) */
    const float wy = -1.15f, wx = 1.72f, wzf = 2.55f, wzr = -2.45f;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? wx : -wx, z = (i & 2) ? wzr : wzf;
        sp_push();
        sp_translate(x, wy, z);
        if (!(i & 2)) sp_rotate(p->steer * 24.0f, 0.0f, 1.0f, 0.0f);   /* + = left; the nose is +z, +x the car's left */
        sp_box3(0.0f, 0.0f, 0.0f, 0.62f, 2.0f, 2.0f, sp_rgb(0.09f, 0.09f, 0.1f));
        sp_box3((i & 1) ? 0.33f : -0.33f, 0.0f, 0.0f, 0.06f, 1.1f, 1.1f, sp_rgb(0.72f, 0.72f, 0.75f));   /* the rim */
        sp_pop();
    }
    /* body: lower shell, bonnet, cabin, roof, spoiler */
    sp_box3(0.0f, -0.55f, 0.1f, 3.6f, 1.3f, 8.2f, paint);                  /* shell */
    sp_box3(0.0f, -0.62f, 4.12f, 3.5f, 0.75f, 0.25f, sp_rgb(0.12f, 0.12f, 0.13f));           /* front bumper */
    sp_box3(0.0f, -0.62f, -3.98f, 3.5f, 0.85f, 0.3f, sp_rgb(0.12f, 0.12f, 0.13f));           /* rear bumper */
    sp_box3(0.0f, 0.18f, 2.55f, 3.4f, 0.2f, 2.9f, sp_shade(paint, 0.95f));   /* bonnet */
    sp_box3(0.0f, 0.18f, 2.55f, 0.9f, 0.24f, 2.95f, stripe);               /* bonnet stripe */
    sp_box3(0.0f, 0.75f, -0.85f, 3.2f, 1.3f, 3.9f, sp_rgb(0.08f, 0.1f, 0.14f));             /* glasshouse */
    sp_box3(0.0f, 1.45f, -0.95f, 3.0f, 0.14f, 3.3f, paint);               /* roof */
    sp_box3(0.0f, 1.54f, -0.95f, 0.9f, 0.06f, 3.3f, stripe);               /* roof stripe */
    sp_box3(0.0f, 1.2f, -3.55f, 3.5f, 0.1f, 0.85f, sp_shade(stripe, 0.8f));   /* the rally wing */
    sp_box3(-1.45f, 0.75f, -3.45f, 0.1f, 0.85f, 0.4f, sp_rgb(0.1f, 0.1f, 0.1f));
    sp_box3(1.45f, 0.75f, -3.45f, 0.1f, 0.85f, 0.4f, sp_rgb(0.1f, 0.1f, 0.1f));
    sp_box3(-1.82f, -0.45f, 0.1f, 0.05f, 0.5f, 6.6f, stripe);              /* door stripes */
    sp_box3(1.82f, -0.45f, 0.1f, 0.05f, 0.5f, 6.6f, stripe);
    sp_box3(-1.05f, -1.3f, -3.85f, 0.7f, 0.9f, 0.06f, sp_rgb(0.05f, 0.05f, 0.05f));          /* mud flaps */
    sp_box3(1.05f, -1.3f, -3.85f, 0.7f, 0.9f, 0.06f, sp_rgb(0.05f, 0.05f, 0.05f));
    /* lights: the rally light pod on the bonnet, headlights, tails (bright on the brakes) */
    for (int i = 0; i < 4; i++) sp_box3(-1.05f + i * 0.7f, 0.42f, 3.75f, 0.42f, 0.42f, 0.2f, sp_rgb(1.0f, 0.97f, 0.82f));
    sp_box3(-1.25f, -0.35f, 4.22f, 0.8f, 0.32f, 0.05f, sp_rgb(0.95f, 0.95f, 0.85f));
    sp_box3(1.25f, -0.35f, 4.22f, 0.8f, 0.32f, 0.05f, sp_rgb(0.95f, 0.95f, 0.85f));
    float tl = braking ? 1.0f : 0.45f;
    sp_box3(-1.3f, -0.25f, -4.15f, 0.75f, 0.32f, 0.05f, sp_rgb(tl, 0.05f * tl, 0.05f * tl));
    sp_box3(1.3f, -0.25f, -4.15f, 0.75f, 0.32f, 0.05f, sp_rgb(tl, 0.05f * tl, 0.05f * tl));
    if (braking) {
        const float glow[12] = { -1.9f, -0.7f, -4.25f, 1.9f, -0.7f, -4.25f, 1.9f, 0.2f, -4.25f, -1.9f, 0.2f, -4.25f };
        sp_glow3(glow, sp_rgba(1.0f, 0.1f, 0.05f, 0.35f));
    }
    if (night) {                                   /* headlights on the road, in three lengths so they fade */
        for (int k = 0; k < 3; k++) {
            const float far = 26.0f + 17.0f * (float)k, wide = 6.0f + 4.0f * (float)k;
            const float beam[12] = { -1.6f, -1.95f, 4.6f, 1.6f, -1.95f, 4.6f, wide, -1.95f, far, -wide, -1.95f, far };
            sp_decal(5);
            sp_glow3(beam, sp_rgba(1.0f, 0.95f, 0.78f, 0.13f));
        }
        sp_decal(0);
    }
    /* the number on the roof, and a marker over your own car on the grid */
    char num[8];
    snprintf(num, sizeof num, "%d", row->player);
    sp_push();
    sp_translate(0.0f, 1.6f, -0.95f);
    sp_rotate(-90.0f, 1, 0, 0);
    sp_rotate(180.0f, 0, 0, 1);
    sp_text(num, -sp_text_w(num, 0.22f) * 0.5f, -0.8f, 0.22f, sp_rgb(0.05f, 0.05f, 0.05f));
    sp_pop();
    if (mine && marker) sp_box3(0.0f, 4.2f + 0.3f * sinf((float)now * 0.006f), 0.0f, 0.6f, 0.6f, 0.6f, sp_rgb(1.0f, 0.85f, 0.1f));
    sp_pop();
}

/* ---- the ground ---- */
float race_speck(float x, float z) {       /* 0..1, one value to a cell */
    uint32_t h = (uint32_t)(int)floorf(x) * 374761393u ^ (uint32_t)(int)floorf(z) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 1023u) / 1023.0f;
}
SpColor race_mix(SpColor a, SpColor b, float k) {
    k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
    return sp_rgb(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k);
}
static SpColor stadium_ground(void *u, float x, float z, float h) {
    const RaceTrack *t = (const RaceTrack *)u;
    float d = race_track_locate(t, x, z, -1, 0, NULL, NULL), n = race_speck(x / 7.0f, z / 7.0f), wide = race_speck(x / 49.0f, z / 49.0f);
    SpColor dirt = sp_rgb(0.53f, 0.37f, 0.22f), line = sp_rgb(0.43f, 0.29f, 0.17f), gravel = sp_rgb(0.55f, 0.51f, 0.45f);
    SpColor grass = race_mix(sp_rgb(0.25f, 0.43f, 0.17f), sp_rgb(0.37f, 0.48f, 0.20f), wide * 0.6f + h * 0.008f);
    SpColor c = d < t->half_w ? race_mix(line, dirt, d / 26.0f) : race_mix(gravel, grass, (d - 78.0f) / 16.0f);
    return sp_shade(c, 0.9f + n * 0.2f);
}
/* Cut into tiles: old and software GL fogs the corners of a quad, not its middle. */
void race_flat(float x0, float z0, float x1, float z1, float y, SpColor c) {
    int nx = (int)((x1 - x0) / 142.0f) + 1, nz = (int)((z1 - z0) / 142.0f) + 1;
    float dx = (x1 - x0) / (float)nx, dz = (z1 - z0) / (float)nz;
    for (int i = 0; i < nx; i++) for (int k = 0; k < nz; k++) {
        float ax = x0 + dx * (float)i, az = z0 + dz * (float)k;
        const float q[12] = { ax, y, az, ax + dx, y, az, ax + dx, y, az + dz, ax, y, az + dz };
        sp_quad3(q, c);
    }
}
/* a strip of road between two offsets from the line, from arc length a to b of one straight */
static void ribbon(const RaceTrack *t, float a, float b, float left, float right, SpColor c) {
    int n = (int)((b - a) / 100.0f) + 1;
    for (int i = 0; i < n; i++) {
        float x0, z0, y0, x1, z1, y1, s0 = a + (b - a) * (float)i / (float)n, s1 = a + (b - a) * (float)(i + 1) / (float)n;
        race_track_point_at(t, s0, &x0, &z0, &y0);
        race_track_point_at(t, s1 - 0.01f, &x1, &z1, &y1);
        float rx0 = cosf(-y0 * RAD), rz0 = sinf(-y0 * RAD), rx1 = cosf(-y1 * RAD), rz1 = sinf(-y1 * RAD);
        const float q[12] = { x0 + rx0 * left, 0, z0 + rz0 * left, x0 + rx0 * right, 0, z0 + rz0 * right,
                              x1 + rx1 * right, 0, z1 + rz1 * right, x1 + rx1 * left, 0, z1 + rz1 * left };
        sp_quad3(q, c);
    }
}
static void road(const RaceTrack *t, float half, int dashes) {
    for (int i = 0; i < t->n; i++) {         /* the corners are filled by a square, then the straights go over them */
        sp_decal(2);
        race_flat(t->x[i] - half, t->z[i] - half, t->x[i] + half, t->z[i] + half, 0, sp_rgb(0.20f, 0.20f, 0.22f));
        ribbon(t, t->cum[i], t->cum[i] + t->len[i], -half, half, sp_rgb(0.20f, 0.20f, 0.22f));
    }
    sp_decal(3);
    for (float s = 0.0f; s < t->total - 24.0f; s += 24.0f) {
        ribbon(t, s, s + 12.0f, -0.4f, 0.4f, sp_rgb(0.85f, 0.82f, 0.62f));
        if (!dashes) continue;
        for (int side = -1; side <= 1; side += 2) ribbon(t, s, s + 24.0f, side * (half - 1.6f), side * (half - 0.8f), sp_rgb(0.85f, 0.85f, 0.85f));
    }
    sp_decal(0);
}

/* ---- what stands on it ---- */
static void tower(const SpBox *b) {
    float n = race_speck(b->x * 0.37f, b->z * 0.53f), foot = b->y - b->h * 0.5f;
    SpColor wall = race_mix(sp_rgb(0.42f, 0.44f, 0.50f), sp_rgb(0.62f, 0.52f, 0.44f), n);
    sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, wall);
    if (b->w < 20.0f || b->d < 20.0f || foot > 2.0f) return;
    int k = 0;
    for (float y = 7.0f; y < b->h - 3.0f; y += 9.0f, k++)      /* a floor of windows, some of them lit */
        sp_box3(b->x, foot + y, b->z, b->w + 0.3f, 3.4f, b->d + 0.3f, race_speck((float)k + b->x, b->z) > 0.78f ? sp_rgb(0.95f, 0.82f, 0.50f) : sp_rgb(0.17f, 0.22f, 0.30f));
}
static void stand(const SpBox *b, int i) {
    float k = b->y < 10.0f ? 0.0f : (b->y < 30.0f ? 0.25f : (b->y < 60.0f ? 0.55f : 0.9f));
    sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, race_mix(sp_rgb(0.34f, 0.35f, 0.38f), sp_rgb(0.52f, 0.54f, 0.60f), k));
    if (b->y < 60.0f || b->y > 125.0f || (b->w < 200.0f && b->d < 200.0f)) return;
    for (int c = 0; c < 150; c++) {                            /* the crowd */
        float x = b->x + (race_speck((float)c, (float)i) - 0.5f) * (b->w - 8.0f), z = b->z + (race_speck((float)c + 500.0f, (float)i) - 0.5f) * (b->d - 8.0f);
        sp_box3(x, b->y + b->h * 0.5f + 1.5f, z, 2.0f, 3.0f, 2.0f, k_livery[(c * 7 + i) & 7][c & 1]);
    }
}

void race_paint_scene(const SpWorld *w, const RaceTrack *t) {
    const float hw = t->half_w;
    if (t->scene == RACE_SCENE_STADIUM) {
        sp_ground(&w->terrain, 7.0f, stadium_ground, (void *)t);
        for (int i = 0; i < w->box_count; i++) stand(&w->boxes[i], i);
    } else if (t->scene == RACE_SCENE_RING) {
        race_flat(-1200, -1200, 1200, 1200, 0, sp_rgb(0.30f, 0.44f, 0.20f));
        sp_decal(1); race_flat(-290, -290, 290, 290, 0, sp_rgb(0.23f, 0.23f, 0.25f));
        sp_decal(2); race_flat(-108, -108, 108, 108, 0, sp_rgb(0.33f, 0.50f, 0.22f));
        sp_decal(3);
        for (float s = 0.0f; s < t->total - 24.0f; s += 24.0f) ribbon(t, s, s + 12.0f, -0.4f, 0.4f, sp_rgb(0.85f, 0.82f, 0.62f));
        sp_decal(0);
        for (int i = 0; i < w->box_count; i++) {
            const SpBox *b = &w->boxes[i];
            int along_x = b->w > b->d, n = (int)((along_x ? b->w : b->d) / 10.0f);
            for (int k = 0; k < n; k++) {                      /* blue and white barriers: something to judge speed by */
                float at = ((float)k + 0.5f) * 10.0f - (float)n * 5.0f;
                sp_box3(b->x + (along_x ? at : 0), b->y - 2.5f, b->z + (along_x ? 0 : at), along_x ? 10.0f : b->w, 7.0f, along_x ? b->d : 10.0f,
                        k & 1 ? sp_rgb(0.90f, 0.90f, 0.90f) : sp_rgb(0.12f, 0.30f, 0.62f));
            }
        }
    } else if (t->scene != RACE_SCENE_CITY) {
        race_paint_land(w, t);
    } else {
        const float pitch = 284.0f, far_edge = 14.0f * 284.0f;
        race_flat(-far_edge, -far_edge, far_edge, far_edge, 0, sp_rgb(0.47f, 0.47f, 0.46f));
        sp_decal(1);
        for (int k = -13; k < 13; k++) {                       /* the streets run between the blocks */
            float c = ((float)k + 0.5f) * pitch;
            race_flat(-far_edge, c - 27.0f, far_edge, c + 27.0f, 0, sp_rgb(0.27f, 0.27f, 0.29f));
            race_flat(c - 27.0f, -far_edge, c + 27.0f, far_edge, 0, sp_rgb(0.27f, 0.27f, 0.29f));
        }
        sp_decal(0);
        road(t, hw, 1);
        for (int i = 0; i < w->box_count; i++) {
            const SpBox *b = &w->boxes[i];
            if (b->h <= 1.0f) sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, sp_rgb(0.80f, 0.12f, 0.10f));          /* hydrants */
            else if (b->y > 2.0f && b->h < 4.0f) sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, sp_rgb(0.56f, 0.56f, 0.58f));   /* the ring road */
            else tower(b);
        }
    }
    /* edge posts every 40 units: red/white, on both sides, a reflector band at the top. Not on the ring: its walls are the edge */
    int i = 0;
    for (float s = 20.0f; t->scene != RACE_SCENE_RING && s < t->total; s += 40.0f, i++) {
        float x, z, yaw;
        race_track_point_at(t, s, &x, &z, &yaw);
        float r = -yaw * (3.14159265f / 180.0f), rx = cosf(r), rz = sinf(r);
        for (int side = -1; side <= 1; side += 2) {
            float px = x + rx * (hw + 4.0f) * side, pz = z + rz * (hw + 4.0f) * side;
            float gy = sp_world_ground(w, px, pz);
            int red = (i & 1);
            sp_box3(px, gy + 1.5f, pz, 0.6f, 3.0f, 0.6f, sp_rgb(red ? 0.85f : 0.92f, red ? 0.12f : 0.92f, red ? 0.1f : 0.9f));
            sp_box3(px, gy + 2.85f, pz, 0.66f, 0.3f, 0.66f, sp_rgb(1.0f, 0.75f, 0.1f));
        }
    }
    /* the start/finish gantry over point 0, and a chequered line on the ground */
    float x0, z0, y0;
    race_track_point_at(t, 0.0f, &x0, &z0, &y0);
    float r = -y0 * (3.14159265f / 180.0f), rx = cosf(r), rz = sinf(r), fx = sinf(r), fz = -cosf(r);
    float gy = sp_world_ground(w, x0, z0);
    float span = hw + 8.0f;
    sp_box3(x0 + rx * span, gy + 9.0f, z0 + rz * span, 2.0f, 18.0f, 2.0f, sp_rgb(0.2f, 0.2f, 0.22f));
    sp_box3(x0 - rx * span, gy + 9.0f, z0 - rz * span, 2.0f, 18.0f, 2.0f, sp_rgb(0.2f, 0.2f, 0.22f));
    sp_push();
    sp_translate(x0, gy, z0);
    sp_rotate(180.0f - y0, 0.0f, 1.0f, 0.0f);      /* local +z along the track, +x across it (to the left) */
    sp_box3(0.0f, 17.0f, 0.0f, span * 2.0f + 2.0f, 4.0f, 1.2f, sp_rgb(0.08f, 0.08f, 0.1f));
    /* the banner: two chequer rows, an orange board between them */
    sp_box3(0.0f, 17.0f, 0.0f, span * 2.0f, 1.9f, 1.35f, sp_rgb(1.0f, 0.55f, 0.08f));
    for (int c = 0; c < 24; c++) {
        float cx = -span + (span * 2.0f) * ((float)c + 0.5f) / 24.0f;
        int dark = c & 1;
        sp_box3(cx, 18.4f, 0.0f, span * 2.0f / 24.0f, 0.9f, 1.3f, sp_rgb(dark ? 0.05f : 0.95f, dark ? 0.05f : 0.95f, dark ? 0.05f : 0.95f));
        sp_box3(cx, 15.6f, 0.0f, span * 2.0f / 24.0f, 0.9f, 1.3f, sp_rgb(dark ? 0.95f : 0.05f, dark ? 0.95f : 0.05f, dark ? 0.95f : 0.05f));
    }
    /* the line itself: 2 rows of chequers across the road, just above the ground */
    for (int row = 0; row < 2; row++)
        for (int c = 0; c < 16; c++) {
            float cx = -hw + (hw * 2.0f) * ((float)c + 0.5f) / 16.0f, cz = -1.0f + row * 2.0f;
            int dark = (c + row) & 1;
            float wx = x0 - rx * cx + fx * cz, wz = z0 - rz * cx + fz * cz;
            float h = sp_world_ground(w, wx, wz) - gy + 0.12f;
            sp_box3(cx, h, cz, hw * 2.0f / 16.0f, 0.06f, 2.0f, sp_rgb(dark ? 0.06f : 0.95f, dark ? 0.06f : 0.95f, dark ? 0.06f : 0.95f));
        }
    sp_pop();
}
