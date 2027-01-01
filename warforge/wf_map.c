#include "wf_map.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "rules/rules.h"

#define CELLS 304
#define CELL 8.0f
#define ORIGIN (-(CELLS - 1) * CELL * 0.5f)      /* so that the middle vertex pair straddles 0 and the field turns onto itself */
#define GRID 78
#define GRID_CELL 32.0f
#define GRID_ORIGIN (-GRID * GRID_CELL * 0.5f)
#define TRUNK 0.35f

static WfMap M;
static int g_built = 0;
static int g_start[GRID * GRID + 1], *g_item;     /* solids by 32 m square: a box's index, or WF_BOXES_MAX + a tree's */

static uint32_t hash2(int x, int z, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u ^ (uint32_t)z * 668265263u ^ seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float rnd(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)((*s >> 8) & 0xffffu) / 65536.0f; }
static float smooth(float t) { t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); return t * t * (3.0f - 2.0f * t); }
static float noise(float x, float z, float cell, uint32_t seed) {             /* -1..1 */
    float gx = floorf(x / cell), gz = floorf(z / cell), fx = smooth(x / cell - gx), fz = smooth(z / cell - gz);
    float v[4];
    for (int i = 0; i < 4; i++) v[i] = (float)(hash2((int)gx + (i & 1), (int)gz + (i >> 1), seed) & 0xffffu) / 32767.5f - 1.0f;
    return (v[0] + (v[1] - v[0]) * fx) * (1.0f - fz) + (v[2] + (v[3] - v[2]) * fx) * fz;
}
static float hills(float x, float z) { return noise(x, z, 290.0f, 7) * 22.0f + noise(x, z, 120.0f, 11) * 8.0f + noise(x, z, 46.0f, 19) * 1.8f; }

static float river_x(float z) { return 120.0f * sinf(z / 230.0f); }
static float off_river(float x, float z) { return fabsf(x - river_x(z)); }
/* metres outside the flat ground of the western base (0 inside); the eastern is the same with the signs turned */
static float off_base(float x, float z) {
    if (x > 0.0f) { x = -x; z = -z; }
    float dx = fmaxf(fmaxf(-1190.0f - x, x + 730.0f), 0.0f), dz = fmaxf(fmaxf(-120.0f - z, z - 190.0f), 0.0f);
    return sqrtf(dx * dx + dz * dz);
}
static float off_flag(float x, float z, int *which) {
    float best = 1e9f;
    for (int f = 0; f < wf_flag_count(); f++) {
        float dx = x - (float)wf_flag_x(f), dz = z - (float)wf_flag_z(f), d = sqrtf(dx * dx + dz * dz);
        if (d < best) { best = d; if (which) *which = f; }
    }
    return best;
}
static float shape(float x, float z) {
    float h = 19.0f + (hills(x, z) + hills(-x, -z)) * 0.75f;
    if (h < 7.0f) h = 7.0f - (7.0f - h) * 0.35f;
    float r = off_river(x, z);
    h = h + (-1.1f - h) * smooth((130.0f - r) / 95.0f);                       /* the valley, and the ford all along it */
    int f = 0;
    float d = off_flag(x, z, &f), flat = f == 2 ? 5.0f : 15.0f;
    h = h + (flat - h) * smooth(((f == 2 ? 105.0f : 190.0f) - d) / 75.0f);
    h = h + (12.0f - h) * smooth((130.0f - off_base(x, z)) / 130.0f);
    float edge = fmaxf(fabsf(x), fabsf(z)) - 1165.0f;                         /* the world ends in a bank */
    return edge > 0.0f ? h + edge * 1.2f : h;
}

static float lowest(const SpBox *b) {
    float y = 1e9f;
    for (int i = 0; i < 9; i++) y = fminf(y, wf_ground(b->x + ((float)(i % 3) - 1.0f) * b->w * 0.5f, b->z + ((float)(i / 3) - 1.0f) * b->d * 0.5f));
    return y;
}
static int crowded(float x, float z, float w, float d, float gap) {
    for (int i = 0; i < M.boxes; i++) {
        const SpBox *b = &M.box[i];
        if (fabsf(b->x - x) < (b->w + w) * 0.5f + gap && fabsf(b->z - z) < (b->d + d) * 0.5f + gap) return 1;
    }
    return 0;
}
static void put(float x, float z, float w, float h, float d) {
    if (M.boxes >= WF_BOXES_MAX / 2) return;
    SpBox b = { x, 0.0f, z, w, h, d };
    float y = lowest(&b) - 0.4f;
    b.h = h + 0.4f;
    b.y = y + b.h * 0.5f;
    M.box[M.boxes++] = b;
}
static void town(int f, int houses, int walls, uint32_t seed, int half) {
    float cx = (float)wf_flag_x(f), cz = (float)wf_flag_z(f);
    for (int i = 0, tries = 0; i < houses && tries < 400; tries++) {
        float a = rnd(&seed) * (half ? 3.14159f : 6.28318f), r = (f == 2 ? 30.0f : 36.0f) + rnd(&seed) * (f == 2 ? 26.0f : 62.0f);
        float w = 8.0f + rnd(&seed) * 9.0f, d = 8.0f + rnd(&seed) * 9.0f, h = 4.0f + rnd(&seed) * 7.0f, x = cx + cosf(a) * r, z = cz + sinf(a) * r;
        if (crowded(x, z, w, d, 7.0f) || (half && crowded(-x, -z, w, d, 7.0f)) || (half && fabsf(z) < d * 0.5f + 4.0f)) continue;
        put(x, z, w, h, d);
        i++;
    }
    for (int i = 0, tries = 0; i < walls && tries < 400; tries++) {           /* something to crouch behind round the flag */
        float a = rnd(&seed) * (half ? 3.14159f : 6.28318f), r = 9.0f + rnd(&seed) * 17.0f, x = cx + cosf(a) * r, z = cz + sinf(a) * r;
        int along = rnd(&seed) < 0.5f;
        float w = along ? 5.0f : 0.8f, d = along ? 0.8f : 5.0f;
        if (crowded(x, z, w, d, 2.5f) || (half && fabsf(z) < 3.0f)) continue;
        put(x, z, w, 1.25f, d);
        i++;
    }
}
static int in_cells(const float lo[2], const float hi[2], int *c, int max) {
    int x0 = (int)((lo[0] - GRID_ORIGIN) / GRID_CELL), x1 = (int)((hi[0] - GRID_ORIGIN) / GRID_CELL);
    int z0 = (int)((lo[1] - GRID_ORIGIN) / GRID_CELL), z1 = (int)((hi[1] - GRID_ORIGIN) / GRID_CELL), n = 0;
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++)
        if (x >= 0 && z >= 0 && x < GRID && z < GRID && n < max) c[n++] = z * GRID + x;
    return n;
}
static int solid_cells(int i, int *c) {
    float lo[2], hi[2];
    if (i < WF_BOXES_MAX) {
        const SpBox *b = &M.box[i];
        lo[0] = b->x - b->w * 0.5f; hi[0] = b->x + b->w * 0.5f; lo[1] = b->z - b->d * 0.5f; hi[1] = b->z + b->d * 0.5f;
    } else {
        const WfTree *t = &M.tree[i - WF_BOXES_MAX];
        lo[0] = t->x - TRUNK; hi[0] = t->x + TRUNK; lo[1] = t->z - TRUNK; hi[1] = t->z + TRUNK;
    }
    return in_cells(lo, hi, c, 16);
}
static void index_solids(void) {
    static int count[GRID * GRID];
    int c[16], total = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < WF_BOXES_MAX + M.trees; i++) {
            if (i >= M.boxes && i < WF_BOXES_MAX) continue;
            int n = solid_cells(i, c);
            for (int k = 0; k < n; k++) { if (pass) g_item[g_start[c[k]] + count[c[k]]] = i; count[c[k]]++; }
        }
        if (pass) break;
        for (int k = 0; k < GRID * GRID; k++) { g_start[k] = total; total += count[k]; count[k] = 0; }
        g_start[GRID * GRID] = total;
        g_item = (int *)malloc(sizeof(int) * (size_t)(total + 1));
        if (!g_item) abort();
    }
}

const WfMap *wf_map(void) {
    if (g_built) return &M;
    SpTerrain *t = &M.world.terrain;
    if (!sp_terrain_init(t, CELLS, CELLS, CELL, ORIGIN, ORIGIN)) abort();
    for (int z = 0; z < CELLS; z++) for (int x = 0; x < CELLS; x++) {
        float h = shape(ORIGIN + (float)x * CELL, ORIGIN + (float)z * CELL);
        sp_terrain_set(t, x, z, h);
        if (h > M.top) M.top = h;
    }
    M.world.floor_y = -50.0f;
    g_built = 1;

    /* the western half, then the same again turned round */
    put(-1090, 168, 26, 9, 18); put(-1050, 168, 26, 9, 18); put(-1010, 168, 26, 9, 18);                /* hangars */
    put(-1010, -84, 16, 5, 9); put(-985, -84, 16, 5, 9); put(-1140, 20, 9, 15, 9); put(-850, 168, 8, 5, 8);
    town(0, 13, 7, 101u, 0);
    town(1, 13, 7, 202u, 0);
    town(2, 5, 4, 303u, 1);
    uint32_t s = 404u;
    for (int i = 0, tries = 0; i < 26 && tries < 2000; tries++) {             /* farms */
        float x = -60.0f - rnd(&s) * 900.0f, z = (rnd(&s) - 0.5f) * 2000.0f, w = 7.0f + rnd(&s) * 8.0f, d = 7.0f + rnd(&s) * 8.0f;
        if (off_river(x, z) < 110.0f || off_base(x, z) < 90.0f || off_flag(x, z, NULL) < 130.0f || crowded(x, z, w, d, 6.0f)) continue;
        put(x, z, w, 3.5f + rnd(&s) * 4.0f, d);
        i++;
    }
    int n = M.boxes;
    for (int i = 0; i < n; i++) { SpBox b = M.box[i]; b.x = -b.x; b.z = -b.z; M.box[M.boxes++] = b; }

    for (int tries = 0; tries < 30000 && M.trees < WF_TREES_MAX - 1; tries++) {
        float x = (rnd(&s) - 0.5f) * 2300.0f, z = (rnd(&s) - 0.5f) * 2300.0f;
        float wood = (noise(x, z, 170.0f, 31) + noise(-x, -z, 170.0f, 31)) * 0.5f;
        if (wood < 0.12f && rnd(&s) > 0.025f) continue;
        if (off_river(x, z) < 52.0f || off_base(x, z) < 45.0f || off_flag(x, z, NULL) < 62.0f || crowded(x, z, 1, 1, 3.0f)) continue;
        for (int k = 0; k < 2; k++) {
            WfTree *tr = &M.tree[M.trees++];
            tr->x = k ? -x : x; tr->z = k ? -z : z;
            tr->y = wf_ground(tr->x, tr->z) - 0.2f;
            tr->h = 7.0f + (float)(hash2((int)x, (int)z, 5) & 15u) * 0.35f;
        }
    }
    M.world.boxes = M.box;
    M.world.box_count = M.boxes;
    index_solids();
    return &M;
}

float wf_ground(float x, float z) { return sp_terrain_sample(&M.world.terrain, x, z); }

static SpBox solid(int i) {
    if (i < WF_BOXES_MAX) return M.box[i];
    const WfTree *t = &M.tree[i - WF_BOXES_MAX];
    SpBox b = { t->x, t->y + t->h * 0.3f, t->z, TRUNK * 2, t->h * 0.6f, TRUNK * 2 };
    return b;
}
float wf_stand(float x, float z, float feet, float step) {
    float h = wf_ground(x, z);
    const float at[2] = { x, z };
    int c[1];
    if (!in_cells(at, at, c, 1)) return h;
    for (int k = g_start[c[0]]; k < g_start[c[0] + 1]; k++) {
        if (g_item[k] >= WF_BOXES_MAX) continue;
        const SpBox *b = &M.box[g_item[k]];
        float top = b->y + b->h * 0.5f;
        if (top > h && top <= feet + step && fabsf(x - b->x) <= b->w * 0.5f && fabsf(z - b->z) <= b->d * 0.5f) h = top;
    }
    return h;
}
int wf_push(float *x, float *z, float feet, float step, float tall, float r) {
    const float lo[2] = { *x - r, *z - r }, hi[2] = { *x + r, *z + r };
    int c[4], n = in_cells(lo, hi, c, 4), hit = 0;
    for (int j = 0; j < n; j++) for (int k = g_start[c[j]]; k < g_start[c[j] + 1]; k++) {
        const SpBox b = solid(g_item[k]);
        if (b.y + b.h * 0.5f <= feet + step || b.y - b.h * 0.5f >= feet + tall) continue;
        float nx = fmaxf(b.x - b.w * 0.5f, fminf(*x, b.x + b.w * 0.5f)), nz = fmaxf(b.z - b.d * 0.5f, fminf(*z, b.z + b.d * 0.5f));
        float dx = *x - nx, dz = *z - nz, d = sqrtf(dx * dx + dz * dz);
        if (d >= r) continue;
        hit = 1;
        if (d > 1e-4f) { *x = nx + dx / d * r; *z = nz + dz / d * r; continue; }
        float ox = b.w * 0.5f + r - fabsf(*x - b.x), oz = b.d * 0.5f + r - fabsf(*z - b.z);      /* inside it: the short way out */
        if (ox < oz) *x += *x > b.x ? ox : -ox; else *z += *z > b.z ? oz : -oz;
    }
    return hit;
}

static float ray_box(const SpBox *b, const float p[3], const float d[3], float len) {
    const float c[3] = { b->x, b->y, b->z }, h[3] = { b->w * 0.5f, b->h * 0.5f, b->d * 0.5f };
    float t0 = 0.0f, t1 = len;
    for (int i = 0; i < 3; i++) {
        float o = c[i] - p[i];
        if (fabsf(d[i]) < 1e-6f) { if (fabsf(o) > h[i]) return len; continue; }
        float a = (o - h[i]) / d[i], e = (o + h[i]) / d[i];
        if (a > e) { float s = a; a = e; e = s; }
        if (a > t0) t0 = a;
        if (e < t1) t1 = e;
        if (t0 > t1) return len;
    }
    return t0;
}
float wf_ray(const float p[3], const float d[3], float len) {
    float best = len;
    /* the earth: step, then close in */
    float flat = sqrtf(d[0] * d[0] + d[2] * d[2]), step = flat > 0.25f ? 5.0f : 2.0f, prev = 0.0f;
    if (p[1] < M.top || d[1] < 0.0f) for (float t = 0.0f; t <= len + step; t += step) {
        float at = t < len ? t : len, y = p[1] + d[1] * at;
        if (y > M.top && d[1] >= 0.0f) break;
        if (y < wf_ground(p[0] + d[0] * at, p[2] + d[2] * at)) {
            float lo = prev, hi = at;
            for (int i = 0; i < 7; i++) {
                float mid = (lo + hi) * 0.5f;
                if (p[1] + d[1] * mid < wf_ground(p[0] + d[0] * mid, p[2] + d[2] * mid)) hi = mid; else lo = mid;
            }
            best = lo;
            break;
        }
        prev = at;
        if (at >= len) break;
    }
    /* the solids, square by square along the way */
    float t = 0.0f;
    int last = -1;
    while (t <= best) {
        float x = p[0] + d[0] * t, z = p[2] + d[2] * t, fx = (x - GRID_ORIGIN) / GRID_CELL, fz = (z - GRID_ORIGIN) / GRID_CELL;
        int cx = (int)floorf(fx), cz = (int)floorf(fz), cell = cz * GRID + cx;
        if (cx >= 0 && cz >= 0 && cx < GRID && cz < GRID && cell != last) {
            for (int k = g_start[cell]; k < g_start[cell + 1]; k++) { const SpBox b = solid(g_item[k]); best = ray_box(&b, p, d, best); }
            last = cell;
        }
        float tx = 1e9f, tz = 1e9f;
        if (d[0] > 1e-6f) tx = ((float)(cx + 1) - fx) * GRID_CELL / d[0]; else if (d[0] < -1e-6f) tx = ((float)cx - fx) * GRID_CELL / d[0];
        if (d[2] > 1e-6f) tz = ((float)(cz + 1) - fz) * GRID_CELL / d[2]; else if (d[2] < -1e-6f) tz = ((float)cz - fz) * GRID_CELL / d[2];
        t += fminf(tx, tz) + 0.01f;
    }
    return best;
}
int wf_clear(const float a[3], const float b[3]) {
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len < 0.01f) return 1;
    for (int i = 0; i < 3; i++) d[i] /= len;
    return wf_ray(a, d, len) >= len - 0.05f;
}
void wf_runway(int team, float *x0, float *x1, float *z, float *half) {
    float s = team ? -1.0f : 1.0f;
    *x0 = s * -1135.0f; *x1 = s * -745.0f; *z = s * 112.0f; *half = 24.0f;
}
