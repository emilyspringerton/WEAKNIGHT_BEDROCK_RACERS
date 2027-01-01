/* wf_paint.c -- the field, the men and the machines, in boxes. Yaw 0 faces -Z, so models have their noses at -z. */
#include <math.h>
#include "wf_view.h"
#include "rules/rules.h"

const SpColor wf_team_color[3] = { { 0.25f, 0.55f, 0.95f, 1 }, { 0.95f, 0.35f, 0.22f, 1 }, { 0.85f, 0.85f, 0.82f, 1 } };
static const SpColor CLOTH[2] = { { 0.27f, 0.37f, 0.50f, 1 }, { 0.56f, 0.40f, 0.26f, 1 } }, HULL[2] = { { 0.32f, 0.42f, 0.50f, 1 }, { 0.62f, 0.48f, 0.30f, 1 } };
static const SpColor DARK = { 0.13f, 0.13f, 0.14f, 1 }, GLASS = { 0.16f, 0.24f, 0.32f, 1 }, SKIN = { 0.80f, 0.62f, 0.48f, 1 };
static float g_eye[3];
static int g_land, g_hull[4][2], g_turret[2], g_map[2];

static SpColor mix(SpColor a, SpColor b, float k) { k = k < 0 ? 0 : (k > 1 ? 1 : k); return sp_rgb(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k); }
static float speck(float x, float z) { uint32_t h = (uint32_t)(int)floorf(x) * 374761393u ^ (uint32_t)(int)floorf(z) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 1023u) / 1023.0f; }

static SpColor earth(void *u, float x, float z, float h) {
    (void)u;
    SpColor meadow = sp_rgb(0.36f, 0.46f, 0.22f), dry = sp_rgb(0.55f, 0.52f, 0.30f), rock = sp_rgb(0.46f, 0.43f, 0.38f), sand = sp_rgb(0.62f, 0.56f, 0.40f), dirt = sp_rgb(0.50f, 0.42f, 0.30f);
    float field = speck(x / 74.0f + 3.0f, z / 58.0f);                             /* a patchwork of fields */
    SpColor c = mix(meadow, dry, field * 0.55f + (h - 20.0f) * 0.008f);
    c = mix(c, rock, (h - 44.0f) / 22.0f);
    c = mix(sand, c, (h - 0.6f) / 3.2f);
    for (int f = 0; f < WF_FLAGS; f++) { float dx = x - (float)wf_flag_x(f), dz = z - (float)wf_flag_z(f), d = sqrtf(dx * dx + dz * dz); if (d < 80.0f) c = mix(dirt, c, (d - 26.0f) / 50.0f); }
    return sp_shade(c, 0.9f + speck(x / 8.0f, z / 8.0f) * 0.18f);
}
static void flat(float x0, float z0, float x1, float z1, float y, SpColor c) {
    int nx = (int)((x1 - x0) / 90.0f) + 1, nz = (int)((z1 - z0) / 90.0f) + 1;
    float dx = (x1 - x0) / (float)nx, dz = (z1 - z0) / (float)nz;
    for (int i = 0; i < nx; i++) for (int k = 0; k < nz; k++) {
        float a = x0 + dx * (float)i, b = z0 + dz * (float)k;
        const float q[12] = { a, y, b, a + dx, y, b, a + dx, y, b + dz, a, y, b + dz };
        sp_quad3(q, c);
    }
}
static void house(const SpBox *b) {
    float n = speck(b->x, b->z), foot = b->y - b->h * 0.5f, top = b->y + b->h * 0.5f;
    if (b->h < 2.0f) { sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, sp_rgb(0.58f, 0.54f, 0.44f)); return; }      /* sandbags */
    SpColor wall = mix(sp_rgb(0.72f, 0.67f, 0.56f), sp_rgb(0.56f, 0.42f, 0.34f), n), roof = mix(sp_rgb(0.45f, 0.22f, 0.16f), sp_rgb(0.28f, 0.29f, 0.32f), speck(b->z, b->x));
    int hangar = b->w > 20.0f || b->d > 20.0f;
    if (hangar) { wall = sp_rgb(0.50f, 0.54f, 0.50f); roof = sp_rgb(0.38f, 0.42f, 0.40f); }
    sp_box3(b->x, b->y, b->z, b->w, b->h, b->d, wall);
    sp_box3(b->x, top + 0.2f, b->z, b->w + 0.8f, 0.5f, b->d + 0.8f, roof);
    sp_box3(b->x, top + 0.8f, b->z, b->w * 0.62f, 0.9f, b->d * 0.62f, sp_shade(roof, 0.9f));
    if (hangar) { sp_box3(b->x, foot + 3.2f, b->z, b->w * 0.72f, 6.4f, b->d + 0.2f, DARK); return; }
    for (float y = foot + 2.3f; y < top - 0.8f; y += 3.1f) {
        int across = (int)(b->w / 3.4f), deep = (int)(b->d / 3.4f);
        for (int i = 0; i < across; i++) sp_box3(b->x + ((float)i - (float)(across - 1) * 0.5f) * 3.4f, y, b->z, 1.1f, 1.2f, b->d + 0.12f, GLASS);
        for (int i = 0; i < deep; i++) sp_box3(b->x, y, b->z + ((float)i - (float)(deep - 1) * 0.5f) * 3.4f, b->w + 0.12f, 1.2f, 1.1f, GLASS);
    }
}
static void tree(const WfTree *t) {
    float n = speck(t->x, t->z), w = t->h * (0.42f + n * 0.14f);
    SpColor leaf = mix(sp_rgb(0.15f, 0.30f, 0.13f), sp_rgb(0.31f, 0.42f, 0.15f), n);
    sp_box3(t->x, t->y + t->h * 0.25f, t->z, 0.55f, t->h * 0.5f, 0.55f, sp_rgb(0.32f, 0.23f, 0.15f));
    if (n < 0.55f) {                             /* a pine */
        sp_box3(t->x, t->y + t->h * 0.42f, t->z, w, t->h * 0.24f, w, leaf);
        sp_box3(t->x, t->y + t->h * 0.64f, t->z, w * 0.7f, t->h * 0.24f, w * 0.7f, sp_shade(leaf, 1.08f));
        sp_box3(t->x, t->y + t->h * 0.87f, t->z, w * 0.36f, t->h * 0.26f, w * 0.36f, sp_shade(leaf, 1.16f));
    } else {
        sp_box3(t->x, t->y + t->h * 0.66f, t->z, w * 1.05f, t->h * 0.46f, w * 1.05f, leaf);
        sp_box3(t->x + w * 0.2f, t->y + t->h * 0.9f, t->z - w * 0.1f, w * 0.6f, t->h * 0.2f, w * 0.6f, sp_shade(leaf, 1.12f));
    }
}
static void field(void) {
    const WfMap *m = wf_map();
    sp_ground(&m->world.terrain, 8.0f, earth, NULL);
    flat(-1216, -1216, 1216, 1216, WF_WATER_Y, sp_rgb(0.22f, 0.40f, 0.48f));
    for (int team = 0; team < 2; team++) {
        float x0, x1, z, half, y, s = team ? -1.0f : 1.0f;
        wf_runway(team, &x0, &x1, &z, &half);
        if (x0 > x1) { float q = x0; x0 = x1; x1 = q; }
        y = 12.03f;
        sp_decal(2);
        flat(x0 - 20, z - half, x1 + 10, z + half, y, sp_rgb(0.30f, 0.30f, 0.32f));
        float ax = s * -980.0f, az = s * -32.0f;
        flat(ax - 105, az - 46, ax + 105, az + 46, y, sp_rgb(0.42f, 0.41f, 0.38f));                 /* the motor pool */
        sp_decal(3);
        for (float x = x0; x < x1; x += 26.0f) flat(x, z - 0.5f, x + 13.0f, z + 0.5f, y, sp_rgb(0.86f, 0.86f, 0.82f));
        for (int k = 0; k < 2; k++) { float px = s * -960.0f, pz = s * (42.0f + 22.0f * (float)k); flat(px - 7, pz - 7, px + 7, pz + 7, y, sp_rgb(0.34f, 0.34f, 0.36f)); flat(px - 2, pz - 2, px + 2, pz + 2, y + 0.01f, sp_rgb(0.9f, 0.8f, 0.3f)); }
        sp_decal(0);
    }
    for (int i = 0; i < m->boxes; i++) house(&m->box[i]);
    for (int i = 0; i < m->trees; i++) tree(&m->tree[i]);
}

/* ---- the machines: origin at the hull's middle as the sim has it ---- */
static void wheel(float x, float y, float z, float r) { sp_box3(x, y, z, 0.3f, r * 2, r * 1.5f, DARK); sp_box3(x, y, z, 0.28f, r * 1.5f, r * 2, DARK); }
static void hull(int kind, int team) {
    const SpColor c = HULL[team], mark = wf_team_color[team];
    if (kind == WF_JEEP) {
        for (int i = 0; i < 4; i++) wheel(i & 1 ? 0.85f : -0.85f, -0.45f, i & 2 ? 1.25f : -1.25f, 0.42f);
        sp_box3(0, -0.12f, 0, 1.7f, 0.5f, 3.7f, c);
        sp_box3(0, 0.2f, -1.2f, 1.6f, 0.25f, 1.2f, sp_shade(c, 1.08f));
        sp_box3(0, 0.55f, -0.55f, 1.5f, 0.55f, 0.06f, GLASS);
        sp_box3(0, 0.25f, 0.35f, 1.5f, 0.3f, 0.5f, DARK);
        sp_box3(0, 0.3f, 1.5f, 1.7f, 0.35f, 0.6f, sp_shade(c, 0.85f));
        sp_box3(0, 0.335f, -1.2f, 0.5f, 0.02f, 0.5f, mark);
    } else if (kind == WF_TANK) {
        for (int s = -1; s <= 1; s += 2) {
            sp_box3((float)s * 1.4f, -0.6f, 0, 0.6f, 1.0f, 6.3f, DARK);
            for (int i = 0; i < 6; i++) sp_box3((float)s * 1.42f, -0.75f, -2.5f + (float)i, 0.64f, 0.6f, 0.6f, sp_rgb(0.25f, 0.25f, 0.26f));
            sp_box3((float)s * 1.45f, 0.0f, 0, 0.75f, 0.12f, 6.4f, sp_shade(c, 0.85f));
        }
        sp_box3(0, -0.2f, 0.1f, 2.3f, 0.9f, 6.0f, c);
        sp_box3(0, 0.1f, -2.5f, 2.3f, 0.35f, 1.2f, sp_shade(c, 1.1f));
        sp_box3(0, 0.32f, 2.2f, 2.0f, 0.3f, 1.5f, sp_shade(c, 0.8f));
        sp_box3(-1.2f, 0.1f, 1.4f, 0.05f, 0.5f, 0.8f, mark); sp_box3(1.2f, 0.1f, 1.4f, 0.05f, 0.5f, 0.8f, mark);
    } else if (kind == WF_PLANE) {
        sp_box3(0, 0, -0.3f, 1.05f, 1.1f, 5.2f, c);
        sp_box3(0, 0.05f, 3.2f, 0.7f, 0.75f, 2.2f, sp_shade(c, 0.94f));
        sp_box3(0, 0.02f, -3.1f, 0.95f, 0.95f, 0.6f, DARK);
        sp_box3(0, 0.75f, -0.1f, 0.7f, 0.5f, 1.5f, GLASS);
        sp_box3(0, -0.25f, -0.6f, 10.6f, 0.16f, 1.7f, sp_shade(c, 1.06f));
        for (int s = -1; s <= 1; s += 2) {
            sp_box3((float)s * 4.0f, -0.16f, -0.6f, 0.9f, 0.03f, 0.9f, mark);
            sp_box3((float)s * 4.0f, -0.34f, -0.6f, 0.9f, 0.03f, 0.9f, mark);
            sp_box3((float)s * 2.0f, -0.3f, -1.7f, 0.12f, 0.12f, 0.9f, DARK);
            sp_box3((float)s * 1.5f, -0.85f, -0.9f, 0.14f, 1.0f, 0.14f, DARK); wheel((float)s * 1.5f, -1.25f, -0.9f, 0.26f);
        }
        sp_box3(0, 0.15f, 3.9f, 3.6f, 0.12f, 0.95f, sp_shade(c, 1.06f));
        sp_box3(0, 0.85f, 3.95f, 0.12f, 1.4f, 1.0f, mark);
    } else {
        sp_box3(0, -0.1f, -0.9f, 1.9f, 1.8f, 3.3f, c);
        sp_box3(0, 0.0f, -2.5f, 1.6f, 1.3f, 0.9f, GLASS);
        sp_box3(0, 0.3f, 2.6f, 0.55f, 0.6f, 4.2f, sp_shade(c, 0.92f));
        sp_box3(0, 1.0f, 4.5f, 0.12f, 1.7f, 0.9f, mark);
        sp_box3(0, 1.1f, -0.7f, 0.7f, 0.5f, 1.4f, sp_shade(c, 0.8f));
        for (int s = -1; s <= 1; s += 2) {
            sp_box3((float)s * 1.0f, -1.6f, -0.8f, 0.12f, 0.12f, 3.6f, DARK);
            sp_box3((float)s * 1.0f, -1.25f, -1.6f, 0.08f, 0.7f, 0.08f, DARK); sp_box3((float)s * 1.0f, -1.25f, 0.1f, 0.08f, 0.7f, 0.08f, DARK);
            sp_box3((float)s * 1.35f, -0.6f, -0.9f, 0.5f, 0.45f, 1.3f, DARK);                   /* the pods */
            sp_box3((float)s * 0.97f, 0.0f, 0.1f, 0.03f, 1.0f, 1.0f, DARK);
            sp_box3((float)s * 0.3f, 0.4f, 2.6f, 0.03f, 0.35f, 0.6f, mark);
        }
    }
}
static void turret(int team) {
    const SpColor c = sp_shade(HULL[team], 1.05f);
    sp_box3(0, 0, 0.25f, 1.9f, 0.7f, 2.5f, c);
    sp_box3(0, 0.0f, -1.15f, 1.1f, 0.55f, 0.5f, sp_shade(c, 0.85f));
    sp_box3(0.45f, 0.42f, 0.6f, 0.6f, 0.2f, 0.6f, sp_shade(c, 0.8f));
}
static void picture(int big) {                   /* the map as a picture, once at each size */
    float size = big ? 560.0f : 196.0f, x0 = big ? 360.0f : 20.0f, y0 = big ? 96.0f : 20.0f;
    int n = big ? 112 : 70;
    const WfMap *m = wf_map();
    for (int i = 0; i < n; i++) for (int k = 0; k < n; k++) {
        float x = ((float)i + 0.5f) / (float)n * 2400.0f - 1200.0f, z = ((float)k + 0.5f) / (float)n * 2400.0f - 1200.0f, h = wf_ground(x, z), lit = 0.85f + (wf_ground(x - 14, z - 14) - wf_ground(x + 14, z + 14)) * -0.035f;
        SpColor c = h < 0.0f ? sp_rgb(0.24f, 0.42f, 0.52f) : sp_shade(earth(NULL, x, z, h), fmaxf(0.5f, fminf(1.15f, lit)));
        float cell = size / (float)n;
        sp_rect(x0 + (float)i * cell, y0 + size - (float)(k + 1) * cell, cell + 0.3f, cell + 0.3f, sp_shade(c, 0.9f));
    }
    for (int i = 0; i < m->trees; i += big ? 1 : 3) sp_rect(x0 + (m->tree[i].x + 1200.0f) / 2400.0f * size - 1, y0 + size - (m->tree[i].z + 1200.0f) / 2400.0f * size - 1, 2, 2, sp_rgb(0.16f, 0.28f, 0.12f));
    for (int i = 0; i < m->boxes; i++) { const SpBox *b = &m->box[i]; if (b->h < 2.0f) continue; float w = fmaxf(2.0f, b->w / 2400.0f * size), d = fmaxf(2.0f, b->d / 2400.0f * size); sp_rect(x0 + (b->x + 1200.0f) / 2400.0f * size - w / 2, y0 + size - (b->z + 1200.0f) / 2400.0f * size - d / 2, w, d, sp_rgb(0.72f, 0.66f, 0.58f)); }
    for (int t = 0; t < 2; t++) { float a, b, z, half; wf_runway(t, &a, &b, &z, &half); if (a > b) { float q = a; a = b; b = q; } sp_rect(x0 + (a + 1200) / 2400 * size, y0 + size - (z + half + 1200) / 2400 * size, (b - a) / 2400 * size, half * 2 / 2400 * size, sp_rgb(0.3f, 0.3f, 0.33f)); }
}
void wf_paint_load(void) {
    g_land = sp_mesh_begin(); field(); sp_mesh_end();
    for (int k = 0; k < 4; k++) for (int t = 0; t < 2; t++) { g_hull[k][t] = sp_mesh_begin(); hull(k, t); sp_mesh_end(); }
    for (int t = 0; t < 2; t++) { g_turret[t] = sp_mesh_begin(); turret(t); sp_mesh_end(); }
    for (int b = 0; b < 2; b++) { g_map[b] = sp_mesh_begin(); picture(b); sp_mesh_end(); }
}
void wf_paint_free(void) {
    sp_mesh_free(g_land);
    for (int k = 0; k < 4; k++) for (int t = 0; t < 2; t++) sp_mesh_free(g_hull[k][t]);
    for (int t = 0; t < 2; t++) { sp_mesh_free(g_turret[t]); sp_mesh_free(g_map[t]); }
}
void wf_paint_map(int big) { sp_mesh_draw(g_map[big]); }

void wf_paint_field(const WfView *v, uint32_t now) {
    for (int k = 0; k < 3; k++) g_eye[k] = v->cam.eye[k];
    sp_mesh_draw(g_land);
    /* tufts and stones underfoot, the same ones wherever you come back to them: without them the ground has no speed */
    if (v->cam.eye[1] - wf_ground(v->cam.eye[0], v->cam.eye[2]) < 14.0f) {
        int cx = (int)floorf(v->cam.eye[0] / 1.5f), cz = (int)floorf(v->cam.eye[2] / 1.5f);
        for (int i = -17; i <= 17; i++) for (int k = -17; k <= 17; k++) {
            float gx = (float)(cx + i), gz = (float)(cz + k), n = speck(gx, gz), m = speck(gz + 91.0f, gx - 37.0f), far = sqrtf((float)(i * i + k * k)) / 17.0f;
            if (n > 0.62f || far > 1.0f) continue;
            float x = (gx + m) * 1.5f, z = (gz + n * 1.6f) * 1.5f, y = wf_ground(x, z), s = (0.045f + 0.085f * m) * fminf(1.0f, (1.0f - far) * 4.0f);
            if (y < 1.2f || (fabsf(x) > 725.0f && fabsf(y - 12.0f) < 0.05f)) continue;
            SpColor c = n < 0.05f ? sp_rgb(0.5f, 0.48f, 0.44f) : sp_shade(earth(NULL, x, z, y), 0.72f + m * 0.62f);
            const float a[12] = { x - s, y - 0.03f, z - s * 0.5f, x + s, y - 0.03f, z + s * 0.5f, x + s * 0.6f, y + s * 1.9f, z + s * 0.5f, x - s * 0.7f, y + s * 1.7f, z - s * 0.5f };
            sp_quad3(a, c);
        }
    }
    if (!v->in_session || !v->see.have) return;
    for (int f = 0; f < WF_FLAGS; f++) {
        float x = (float)wf_flag_x(f), z = (float)wf_flag_z(f), y = wf_ground(x, z), up = 2.0f + 9.0f * fabsf((float)v->see.now.flag[f].way) * 0.01f;
        int o = v->see.now.flag[f].owner, lean = v->see.now.flag[f].way < 0 ? 0 : 1;
        sp_box3(x, y + 6.0f, z, 0.22f, 12.0f, 0.22f, sp_rgb(0.8f, 0.8f, 0.8f));
        sp_box3(x, y + 0.3f, z, 2.2f, 0.6f, 2.2f, sp_rgb(0.5f, 0.5f, 0.5f));
        for (int i = 0; i < 5; i++) sp_box3(x + 0.5f + (float)i * 0.62f, y + up + sinf((float)now * 0.006f - (float)i * 0.9f) * 0.14f * (float)i * 0.4f, z, 0.64f, 1.9f, 0.08f, sp_shade(wf_team_color[o >= 0 ? o : (abs(v->see.now.flag[f].way) < 4 ? 2 : lean)], o >= 0 ? 1.0f : 0.75f));
    }
}

/* ---- a man: feet at p ---- */
static void gun(int w, float k) {                /* pointing down -z from the grip */
    if (w == WF_ROCKET) { sp_box3(0, 0.05f * k, -0.15f * k, 0.13f * k, 0.13f * k, 1.35f * k, sp_rgb(0.33f, 0.36f, 0.26f)); sp_box3(0, 0.05f * k, -0.92f * k, 0.2f * k, 0.2f * k, 0.3f * k, sp_rgb(0.25f, 0.28f, 0.2f)); return; }
    if (w == WF_GRENADE) { sp_box3(0, 0.03f * k, -0.1f * k, 0.09f * k, 0.13f * k, 0.09f * k, sp_rgb(0.22f, 0.32f, 0.18f)); return; }
    if (w == WF_WRENCH) { sp_box3(0, 0.02f * k, -0.25f * k, 0.05f * k, 0.05f * k, 0.5f * k, sp_rgb(0.7f, 0.7f, 0.72f)); sp_box3(0, 0.02f * k, -0.52f * k, 0.17f * k, 0.06f * k, 0.14f * k, sp_rgb(0.7f, 0.7f, 0.72f)); return; }
    float len = w == WF_SNIPER ? 1.15f : (w == WF_SMG ? 0.55f : 0.85f);
    sp_box3(0, 0, -len * 0.3f * k, 0.06f * k, 0.1f * k, len * 0.7f * k, sp_rgb(0.18f, 0.18f, 0.19f));
    sp_box3(0, 0.01f * k, -len * 0.8f * k, 0.03f * k, 0.03f * k, len * 0.5f * k, DARK);
    sp_box3(0, -0.03f * k, 0.18f * k, 0.05f * k, 0.12f * k, 0.28f * k, sp_rgb(0.36f, 0.25f, 0.16f));
    sp_box3(0, -0.13f * k, -0.2f * k, 0.045f * k, 0.18f * k, 0.09f * k, DARK);
    if (w == WF_SNIPER) sp_box3(0, 0.1f * k, -0.2f * k, 0.05f * k, 0.05f * k, 0.3f * k, DARK);
}
static void upper(float pitch, int team, int w) {
    const SpColor c = CLOTH[team];
    sp_box3(0, 1.1f, 0, 0.5f, 0.62f, 0.3f, c);
    sp_box3(0, 1.08f, 0.2f, 0.36f, 0.44f, 0.16f, sp_shade(c, 0.75f));
    sp_box3(0, 1.3f, -0.155f, 0.14f, 0.1f, 0.02f, wf_team_color[team]);
    sp_box3(0, 1.55f, 0, 0.24f, 0.26f, 0.26f, SKIN);
    sp_box3(0, 1.68f, 0.01f, 0.32f, 0.16f, 0.36f, sp_shade(c, 0.8f));
    if (w < 0) return;
    sp_push();
    sp_translate(0.14f, 1.32f, -0.1f);
    sp_rotate(pitch, 1, 0, 0);
    sp_box3(0.1f, -0.06f, -0.14f, 0.13f, 0.13f, 0.46f, c);
    sp_box3(-0.24f, -0.08f, -0.24f, 0.13f, 0.13f, 0.52f, c);
    sp_translate(0.02f, 0.02f, -0.3f);
    gun(w, 1.0f);
    sp_pop();
}
void wf_paint_man(const float p[3], float yaw, float pitch, int team, int w, int moving, int chute, uint32_t now) {
    const SpColor c = sp_shade(CLOTH[team], 0.85f);
    float away = fabsf(p[0] - g_eye[0]) + fabsf(p[2] - g_eye[2]), hx, hy;
    if (away < 0.5f) return;                     /* somebody is standing in your eyes */
    if (away > 12.0f && !sp_project(p[0], p[1] + 1.0f, p[2], &hx, &hy)) return;
    if (away > 260.0f && !chute) { sp_box3(p[0], p[1] + 0.45f, p[2], 0.45f, 0.9f, 0.35f, c); sp_box3(p[0], p[1] + 1.3f, p[2], 0.5f, 0.85f, 0.4f, CLOTH[team]); return; }
    float swing = moving ? sinf((float)now * 0.011f + p[0]) * 32.0f : 0.0f;
    sp_push();
    sp_translate(p[0], p[1], p[2]);
    sp_rotate(yaw, 0, 1, 0);
    for (int s = -1; s <= 1; s += 2) {
        sp_push();
        sp_translate((float)s * 0.13f, 0.82f, 0);
        sp_rotate(swing * (float)s, 1, 0, 0);
        sp_box3(0, -0.36f, 0, 0.2f, 0.74f, 0.22f, c);
        sp_box3(0, -0.76f, -0.05f, 0.21f, 0.12f, 0.32f, DARK);
        sp_pop();
    }
    upper(pitch, team, w);
    if (chute) {
        sp_box3(0, 7.0f, 0, 5.2f, 0.5f, 5.2f, sp_rgb(0.86f, 0.85f, 0.78f));
        sp_box3(0, 7.5f, 0, 3.4f, 0.6f, 3.4f, sp_rgb(0.92f, 0.91f, 0.84f));
        for (int i = 0; i < 4; i++) { const float a[3] = { i & 1 ? 2.4f : -2.4f, 6.8f, i & 2 ? 2.4f : -2.4f }, b[3] = { 0, 1.5f, 0 }; sp_line3(a, b, 1.0f, sp_rgba(0.8f, 0.8f, 0.8f, 0.6f)); }
    }
    sp_pop();
}
void wf_paint_car(const SpPose *p, const SpPose *aim, const WfCarNews *c, uint32_t now) {
    int t = c->team == 1;
    sp_push();
    sp_translate(p->pos[0], p->pos[1], p->pos[2]);
    sp_rotate(p->ang[0], 0, 1, 0);
    sp_rotate(p->ang[1], 1, 0, 0);
    sp_rotate(-p->ang[2], 0, 0, 1);
    sp_mesh_draw(g_hull[c->kind][t]);
    float turn = aim->ang[0] - p->ang[0];
    if (c->kind == WF_TANK) {
        sp_push();
        sp_translate(0, 0.72f, -0.2f);
        sp_rotate(turn, 0, 1, 0);
        sp_mesh_draw(g_turret[t]);
        sp_push();
        sp_rotate(aim->ang[1] - p->ang[1] * cosf(turn * 0.01745f), 1, 0, 0);
        sp_box3(0, 0.05f, -2.9f, 0.2f, 0.2f, 3.4f, sp_shade(HULL[t], 0.7f));
        sp_box3(0, 0.05f, -4.5f, 0.3f, 0.3f, 0.4f, DARK);
        sp_pop();
        if (c->crew[1]) { sp_translate(0.45f, -0.55f, 0.6f); upper(0.0f, t, -1); }
        sp_pop();
    } else if (c->kind == WF_JEEP) {
        if (c->crew[0]) { sp_push(); sp_translate(-0.4f, -0.55f, 0.35f); upper(0.0f, t, -1); sp_pop(); }
        sp_push();
        sp_translate(0, 0.9f, 1.1f);
        sp_rotate(c->crew[1] ? turn : 0.0f, 0, 1, 0);
        if (c->crew[1]) { sp_push(); sp_translate(0, -0.8f, 0.5f); upper(0.0f, t, -1); sp_pop(); }
        sp_rotate(c->crew[1] ? aim->ang[1] : 8.0f, 1, 0, 0);
        sp_box3(0, 0.25f, -0.5f, 0.09f, 0.12f, 1.3f, DARK);
        sp_pop();
        sp_box3(0, 0.7f, 1.1f, 0.1f, 0.8f, 0.1f, DARK);
    } else if (c->kind == WF_PLANE) {
        float spin = (float)(now % 360u) * (c->throttle > 0.02f || !c->landed ? 3.1f : 0.0f);
        sp_push();
        sp_translate(0, 0.02f, -3.5f);
        sp_rotate(spin, 0, 0, 1);
        sp_box3(0, 0, 0, 2.6f, 0.16f, 0.05f, DARK);
        sp_box3(0, 0, 0, 0.3f, 0.3f, 0.3f, wf_team_color[t]);
        sp_pop();
        if (c->crew[0]) sp_box3(0, 0.85f, 0.0f, 0.3f, 0.32f, 0.3f, SKIN);
    } else {
        float spin = c->throttle > 0.02f ? (float)(now % 720u) * 2.35f * (0.3f + c->throttle) : 20.0f;
        sp_push();
        sp_translate(0, 1.5f, -0.7f);
        sp_rotate(spin, 0, 1, 0);
        sp_box3(0, 0, 0, 10.5f, 0.06f, 0.34f, DARK);
        sp_box3(0, 0, 0, 0.34f, 0.06f, 10.5f, DARK);
        sp_pop();
        sp_push();
        sp_translate(0.16f, 1.1f, 4.6f);
        sp_rotate(spin * 1.7f, 1, 0, 0);
        sp_box3(0, 0, 0, 0.05f, 1.7f, 0.14f, DARK);
        sp_pop();
        if (c->crew[1]) { sp_push(); sp_translate(0.9f, -1.35f, 0.2f); sp_rotate(turn, 0, 1, 0); upper(aim->ang[1], t, WF_RIFLE); sp_pop(); }
    }
    sp_pop();
}

void wf_paint_hand(const WfView *v, uint32_t now) {
    const WfMe *me = &v->see.now.me;
    int mounted = me->ride >= 0, w = mounted ? WF_MG : wf_kit_weapon(me->kit, me->slot);
    float z = v->zoom, k = v->kick, bob = sinf(v->step) * 0.012f * (1.0f - z), reload = (float)me->reload_ms > 0 ? 1.0f : 0.0f;
    if (w == WF_SNIPER && z > 0.85f) return;     /* looking through the glass */
    (void)now;
    sp_overlay3(58.0f);
    sp_translate((0.27f + bob) * (1.0f - z), -0.27f + 0.13f * z + fabsf(bob) * 0.8f - reload * 0.16f, -0.72f + k * 0.07f);
    sp_rotate(k * 3.0f - reload * 24.0f, 1, 0, 0);
    if (!mounted) { const SpColor c = CLOTH[me->team]; sp_box3(0.05f, -0.1f, 0.24f, 0.08f, 0.08f, 0.4f, c); sp_box3(0.02f, -0.07f, 0.03f, 0.07f, 0.07f, 0.08f, SKIN); sp_box3(-0.1f, -0.11f, 0.02f, 0.075f, 0.075f, 0.42f, c); sp_box3(-0.03f, -0.06f, -0.2f, 0.07f, 0.06f, 0.09f, SKIN); }
    if (mounted) { sp_box3(0, 0.02f, -0.5f, 0.07f, 0.09f, 1.1f, DARK); sp_box3(0, 0.0f, 0.0f, 0.14f, 0.16f, 0.4f, sp_rgb(0.2f, 0.2f, 0.21f)); sp_box3(0.12f, 0.02f, 0.0f, 0.14f, 0.12f, 0.2f, sp_rgb(0.33f, 0.36f, 0.26f)); }
    else gun(w, 0.62f);
}
