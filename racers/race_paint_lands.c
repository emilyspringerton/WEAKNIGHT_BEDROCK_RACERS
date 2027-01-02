/* race_paint_lands.c -- the look of the three places in race_lands.c: a mountain, a desert, a container port at night. */
#include <math.h>
#include "race_lands.h"
#include "race_paint_lands.h"

int race_is_night(int scene) { return scene == RACE_SCENE_DOCKS; }

static SpColor pass_ground(void *u, float x, float z, float h) {
    const RaceTrack *t = (const RaceTrack *)u;
    float d = race_track_locate(t, x, z, -1, 0, NULL, NULL), n = race_speck(x / 9.0f, z / 9.0f), wide = race_land_noise(x / 60.0f, z / 60.0f);
    SpColor meadow = race_mix(sp_rgb(0.27f, 0.42f, 0.18f), sp_rgb(0.42f, 0.47f, 0.24f), wide), rock = race_mix(sp_rgb(0.42f, 0.40f, 0.38f), sp_rgb(0.53f, 0.50f, 0.46f), n);
    SpColor c = race_mix(meadow, rock, (h - 108.0f + wide * 50.0f) / 60.0f);
    c = race_mix(c, sp_rgb(0.90f, 0.93f, 0.97f), (h - 178.0f + wide * 46.0f) / 22.0f);
    if (d < t->half_w + 20.0f) c = race_mix(sp_rgb(0.52f, 0.49f, 0.44f), c, (d - t->half_w - 8.0f) / 12.0f);
    return sp_shade(c, 0.93f + n * 0.13f);
}
static SpColor dust_ground(void *u, float x, float z, float h) {
    const RaceTrack *t = (const RaceTrack *)u;
    float d = race_track_locate(t, x, z, -1, 0, NULL, NULL), n = race_speck(x / 9.0f, z / 9.0f), wide = race_land_noise(x / 80.0f, z / 80.0f);
    SpColor sand = race_mix(sp_rgb(0.80f, 0.60f, 0.36f), sp_rgb(0.90f, 0.73f, 0.47f), wide * 0.7f + h * 0.006f);
    SpColor track = race_mix(sp_rgb(0.50f, 0.31f, 0.19f), sp_rgb(0.62f, 0.41f, 0.25f), fabsf(d - 12.0f) / 30.0f);       /* worn darkest where cars run */
    return sp_shade(race_mix(track, sand, (d - t->half_w + 8.0f) / 14.0f), 0.93f + n * 0.12f);
}

/* a strip between two offsets from the line, laid over the land; the line's direction is eased through the bends */
static void edge(const SpWorld *w, const RaceTrack *t, float s, float off, float lift, float *v) {
    float x, z, ax, az, bx, bz;
    race_track_point_at(t, s, &x, &z, NULL);
    race_track_point_at(t, s - 14.0f, &ax, &az, NULL);
    race_track_point_at(t, s + 14.0f, &bx, &bz, NULL);
    float dx = bx - ax, dz = bz - az, l = sqrtf(dx * dx + dz * dz) + 1e-4f;
    v[0] = x - dz / l * off; v[2] = z + dx / l * off;
    v[1] = sp_world_ground(w, v[0], v[2]) + lift;
}
static void strip(const SpWorld *w, const RaceTrack *t, float s0, float s1, float left, float right, float lift, SpColor c) {
    float q[12];
    edge(w, t, s0, left, lift, q); edge(w, t, s0, right, lift, q + 3); edge(w, t, s1, right, lift, q + 6); edge(w, t, s1, left, lift, q + 9);
    sp_quad3(q, c);
}
static void mountain_road(const SpWorld *w, const RaceTrack *t) {
    const int n = (int)(t->total / 9.0f);
    const float ds = t->total / (float)n, hw = t->half_w;
    for (int i = 0; i < n; i++) {
        const float s = (float)i * ds, e = s + ds;
        const int paved = brr_track_surface(t->id, (int)(s / t->total * 1000.0f), 0) == 0;
        const SpColor c = paved ? sp_shade(sp_rgb(0.23f, 0.23f, 0.25f), 0.97f + 0.06f * race_speck((float)i, 3.0f)) : sp_shade(sp_rgb(0.56f, 0.53f, 0.48f), 0.94f + 0.12f * race_speck((float)i, 3.0f));
        sp_decal(2);
        for (int k = 0; k < 6; k++) strip(w, t, s, e, -hw + hw * (float)k / 3.0f, -hw + hw * (float)(k + 1) / 3.0f, 0.10f, c);
        if (!paved) continue;
        sp_decal(3);
        for (int side = -1; side <= 1; side += 2) strip(w, t, s, e, (float)side * (hw - 1.8f) - 0.45f, (float)side * (hw - 1.8f) + 0.45f, 0.14f, sp_rgb(0.88f, 0.88f, 0.86f));
        if (i % 3 != 2) strip(w, t, s, e, -0.4f, 0.4f, 0.14f, sp_rgb(0.88f, 0.78f, 0.38f));
    }
    sp_decal(0);
}
/* chevrons on the outside of anything tight: the only warning a stranger gets */
static void chevrons(const SpWorld *w, const RaceTrack *t) {
    for (float s = 0.0f; s < t->total; s += 26.0f) {
        float y0, y1, v[3];
        race_track_point_at(t, s - 45.0f, NULL, NULL, &y0);
        race_track_point_at(t, s + 45.0f, NULL, NULL, &y1);
        const float bend = race_wrap_deg(y1 - y0);
        if (fabsf(bend) < 34.0f) continue;
        edge(w, t, s, (bend > 0.0f ? 1.0f : -1.0f) * (t->half_w + 15.0f), 0.0f, v);
        float yaw;
        race_track_point_at(t, s, NULL, NULL, &yaw);
        sp_push();
        sp_translate(v[0], v[1], v[2]);
        sp_rotate(180.0f + yaw, 0.0f, 1.0f, 0.0f);
        sp_box3(0.0f, 2.0f, 0.0f, 0.5f, 4.0f, 0.5f, sp_rgb(0.3f, 0.3f, 0.3f));
        sp_box3(0.0f, 5.2f, 0.0f, 7.0f, 4.2f, 0.4f, sp_rgb(0.97f, 0.80f, 0.10f));
        for (int k = 0; k < 3; k++) {                       /* an arrowhead: three bars, the middle one furthest the way to go */
            const float way = bend > 0.0f ? 1.0f : -1.0f;
            sp_box3(way * (k == 1 ? 1.5f : -0.2f), 4.0f + 1.2f * (float)k, 0.0f, 2.4f, 0.95f, 0.6f, sp_rgb(0.08f, 0.08f, 0.08f));
        }
        sp_pop();
    }
}
static void fir(const SpBox *b) {
    const float foot = b->y - b->h * 0.5f, n = race_speck(b->x, b->z), h = b->h;
    const SpColor c = race_mix(sp_rgb(0.10f, 0.26f, 0.14f), sp_rgb(0.20f, 0.36f, 0.17f), n), top = foot > 150.0f ? race_mix(c, sp_rgb(0.9f, 0.93f, 0.97f), 0.6f) : sp_shade(c, 1.18f);
    sp_box3(b->x, foot + h * 0.15f, b->z, 1.6f, h * 0.3f, 1.6f, sp_rgb(0.30f, 0.21f, 0.14f));
    sp_box3(b->x, foot + h * 0.38f, b->z, h * 0.46f, h * 0.24f, h * 0.46f, c);
    sp_box3(b->x, foot + h * 0.60f, b->z, h * 0.33f, h * 0.22f, h * 0.33f, sp_shade(c, 1.08f));
    sp_box3(b->x, foot + h * 0.83f, b->z, h * 0.18f, h * 0.26f, h * 0.18f, top);
}
static void cactus(const SpBox *b) {
    const float foot = b->y - b->h * 0.5f, n = race_speck(b->x, b->z);
    const SpColor c = race_mix(sp_rgb(0.23f, 0.42f, 0.20f), sp_rgb(0.36f, 0.50f, 0.26f), n);
    sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, c);
    for (int k = -1; k <= 1; k += 2) {
        const float at = foot + b->h * (k > 0 ? 0.48f : 0.60f);
        sp_box3(b->x + (float)k * 2.0f, at, b->z, 2.4f, 1.4f, 1.4f, sp_shade(c, 0.92f));
        sp_box3(b->x + (float)k * 3.1f, at + 2.0f, b->z, 1.4f, 4.4f + n, 1.4f, c);
    }
}
static void mesa(const SpBox *b) {                          /* in bands */
    const float foot = b->y - b->h * 0.5f;
    const int n = (int)(b->h / 17.0f) + 1;
    for (int k = 0; k < n; k++) {
        const float y0 = foot + b->h * (float)k / (float)n, hh = b->h / (float)n, in = 1.0f - 0.03f * (float)(k % 3);
        sp_box3(b->x, y0 + hh * 0.5f, b->z, b->w * in, hh, b->d * in, race_mix(sp_rgb(0.62f, 0.31f, 0.19f), sp_rgb(0.80f, 0.50f, 0.31f), race_speck((float)k, 11.0f)));
    }
}
static void jumps(const SpWorld *w, const RaceTrack *t) {   /* flags either side of every lip, and a pale line to aim at */
    for (int i = 0; i < brr_jump_count(t->id); i++) {
        const float s = (float)brr_jump_at(i) * 0.001f * t->total;
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k < 2; k++) {
            float v[3];
            edge(w, t, s - 34.0f * (float)k, (float)side * (t->half_w + 2.0f), 0.0f, v);
            sp_box3(v[0], v[1] + 9.0f, v[2], 0.7f, 18.0f, 0.7f, sp_rgb(0.92f, 0.92f, 0.90f));
            sp_box3(v[0], v[1] + 14.5f, v[2], 3.4f, 7.0f, 3.4f, k ? sp_rgb(0.98f, 0.82f, 0.12f) : sp_rgb(0.95f, 0.36f, 0.08f));
        }
        sp_decal(2);
        for (int k = 0; k < 12; k++) strip(w, t, s - 7.0f, s - 3.0f, t->half_w * ((float)k / 6.0f - 1.0f), t->half_w * ((float)(k + 1) / 6.0f - 1.0f), 0.2f, k & 1 ? sp_rgb(0.95f, 0.93f, 0.86f) : sp_rgb(0.95f, 0.45f, 0.10f));
        sp_decal(0);
    }
}

/* ---- the port ---- */
static const SpColor k_steel[7] = { { 0.50f, 0.17f, 0.13f, 1 }, { 0.12f, 0.27f, 0.46f, 1 }, { 0.14f, 0.38f, 0.33f, 1 }, { 0.58f, 0.36f, 0.10f, 1 },
                                    { 0.40f, 0.42f, 0.45f, 1 }, { 0.20f, 0.36f, 0.18f, 1 }, { 0.44f, 0.24f, 0.38f, 1 } };
static void containers(const SpBox *b) {
    const float foot = b->y - b->h * 0.5f;
    const int tiers = (int)(b->h / 5.2f + 0.5f);
    for (int k = 0; k < tiers; k++) for (int side = -1; side <= 1; side += 2) {
        const float n = race_speck(b->x + (float)k * 7.0f, b->z + (float)side * 3.0f), y = foot + 5.2f * ((float)k + 0.5f), z = b->z + (float)side * 2.6f;
        const SpColor c = sp_shade(k_steel[(int)(n * 6.99f)], 0.80f + 0.12f * (float)k);
        sp_box3(b->x, y, z, b->w, 5.0f, 5.0f, c);
        for (int r = -3; r <= 3; r += 2) sp_box3(b->x + (float)r * 3.2f, y, z, 1.0f, 4.4f, 5.16f, sp_shade(c, 0.82f));           /* ribs */
    }
}
static void lamp(const RaceTrack *t, const SpWorld *w, float s, float side) {
    float v[3], at[3];
    edge(w, t, s, side * (t->half_w + 6.0f), 0.0f, v);
    edge(w, t, s, side * (t->half_w - 6.0f), 0.0f, at);
    sp_box3(v[0], 13.0f, v[2], 0.9f, 26.0f, 0.9f, sp_rgb(0.30f, 0.31f, 0.34f));
    sp_box3((v[0] + at[0]) * 0.5f, 26.0f, (v[2] + at[2]) * 0.5f, fabsf(v[0] - at[0]) + 0.9f, 0.7f, fabsf(v[2] - at[2]) + 0.9f, sp_rgb(0.30f, 0.31f, 0.34f));
    sp_box3(at[0], 25.4f, at[2], 3.6f, 0.8f, 3.6f, sp_rgb(1.0f, 0.93f, 0.72f));
    for (int ring = 0; ring < 5; ring++) for (int k = 0; k < 8; k++) {       /* the pool of light under it, brighter toward the middle */
        const float r = 11.0f + 8.5f * (float)ring, a = (float)k * 0.7853982f, b = a + 0.3926991f, c = a + 0.7853982f;
        const float q[12] = { at[0], 0.16f, at[2], at[0] + cosf(a) * r, 0.16f, at[2] + sinf(a) * r, at[0] + cosf(b) * r, 0.16f, at[2] + sinf(b) * r, at[0] + cosf(c) * r, 0.16f, at[2] + sinf(c) * r };
        sp_decal(4);
        sp_glow3(q, sp_rgba(1.0f, 0.78f, 0.45f, 0.055f));
    }
    sp_decal(0);
}
static void docks(const SpWorld *w, const RaceTrack *t) {
    const float hw = t->half_w;
    race_flat(-2600, -2600, 2600, -542, -7.0f, sp_rgb(0.05f, 0.09f, 0.15f));                    /* the harbour */
    race_flat(-2600, -542, 2600, 2600, 0, sp_rgb(0.17f, 0.18f, 0.20f));
    const float wall[12] = { -2600, -7, -542, 2600, -7, -542, 2600, 0, -542, -2600, 0, -542 };
    sp_quad3(wall, sp_rgb(0.24f, 0.24f, 0.25f));
    for (int i = 0; i < t->n; i++) {
        sp_decal(2);
        for (float s = t->cum[i]; s < t->cum[i] + t->len[i]; s += 40.0f) strip(w, t, s, fminf(s + 40.0f, t->cum[i] + t->len[i]), -hw, hw, 0.02f, sp_rgb(0.12f, 0.12f, 0.14f));
    }
    sp_decal(3);
    for (float s = 0.0f; s < t->total; s += 12.0f) {
        for (int side = -1; side <= 1; side += 2) strip(w, t, s, fminf(s + 12.0f, t->total), (float)side * (hw - 1.5f) - 0.5f, (float)side * (hw - 1.5f) + 0.5f, 0.05f, sp_rgb(0.80f, 0.66f, 0.14f));
        if ((int)(s / 12.0f) % 3 == 0) strip(w, t, s, fminf(s + 12.0f, t->total), -0.4f, 0.4f, 0.05f, sp_rgb(0.62f, 0.62f, 0.60f));
    }
    sp_decal(0);
    for (int i = 0; i < w->box_count; i++) {
        const SpBox *b = &w->boxes[i];
        if (b->w > 1000.0f) sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, sp_rgb(0.62f, 0.52f, 0.12f));
        else if (b->h > 60.0f) sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, sp_rgb(0.72f, 0.40f, 0.10f));      /* crane legs */
        else containers(b);
    }
    for (int i = 0; i < 2; i++) {                                                                        /* a ship under each pair of booms */
        const float x = -240.0f + 520.0f * (float)i, z = -640.0f;
        sp_box3(x, 2.0f, z, 440.0f, 22.0f, 74.0f, i ? sp_rgb(0.28f, 0.10f, 0.10f) : sp_rgb(0.10f, 0.14f, 0.22f));
        sp_box3(x - 180.0f, 38.0f, z, 42.0f, 54.0f, 66.0f, sp_rgb(0.52f, 0.53f, 0.55f));
        for (int k = 0; k < 4; k++) sp_box3(x - 180.0f, 24.0f + 11.0f * (float)k, z, 42.6f, 3.0f, 60.0f, sp_rgb(0.96f, 0.84f, 0.50f));
        for (int k = 0; k < 11; k++) for (int r = -2; r <= 2; r++) {
            const int tiers = 1 + (int)(race_speck((float)k, (float)(r + i * 9)) * 4.0f);
            const SpBox b = { x - 130.0f + 27.0f * (float)k, 13.0f + 2.6f * (float)tiers, z + 12.0f * (float)r, 24.4f, 5.2f * (float)tiers, 10.4f };
            containers(&b);
        }
    }
    int k = 0;
    for (float s = 60.0f; s < t->total; s += 120.0f, k++) lamp(t, w, s, k & 1 ? 1.0f : -1.0f);
}

void race_paint_land(const SpWorld *w, const RaceTrack *t) {
    int n;
    const SpBox *far = race_land_far(t->scene, &n);
    if (t->scene == RACE_SCENE_DOCKS) {
        docks(w, t);
        for (int i = 0; i < n; i++) {
            if (far[i].y > 60.0f) { sp_box3(far[i].x, far[i].y, far[i].z, far[i].w, far[i].h, far[i].d, sp_rgb(0.72f, 0.40f, 0.10f)); continue; }
            containers(&far[i]);
        }
        return;
    }
    sp_ground(&w->terrain, 10.0f, t->scene == RACE_SCENE_PASS ? pass_ground : dust_ground, (void *)t);
    for (int pass = 0; pass < 2; pass++) {
        const SpBox *list = pass ? far : w->boxes;
        for (int i = 0; i < (pass ? n : w->box_count); i++) {
            const SpBox *b = &list[i];
            if (b->w > 60.0f) mesa(b);
            else if (b->w < 2.5f) { if (t->scene == RACE_SCENE_PASS) fir(b); else cactus(b); }
            else sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, t->scene == RACE_SCENE_PASS ? sp_shade(sp_rgb(0.47f, 0.45f, 0.43f), 0.85f + 0.3f * race_speck(b->x, b->z)) : sp_shade(sp_rgb(0.66f, 0.38f, 0.24f), 0.85f + 0.3f * race_speck(b->x, b->z)));
        }
    }
    if (t->scene == RACE_SCENE_PASS) mountain_road(w, t);
    else jumps(w, t);
    chevrons(w, t);
}
