#include "sp_terrain.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int sp_terrain_init(SpTerrain *t, int width, int height, float cell_size, float origin_x, float origin_z) {
    memset(t, 0, sizeof *t);
    if (width < 2 || height < 2 || cell_size <= 0.0f) return 0;
    t->heights = (float *)calloc((size_t)width * (size_t)height, sizeof(float));
    if (!t->heights) return 0;
    t->width = width; t->height = height; t->cell_size = cell_size;
    t->origin_x = origin_x; t->origin_z = origin_z;
    return 1;
}
void sp_terrain_free(SpTerrain *t) { free(t->heights); memset(t, 0, sizeof *t); }

float sp_terrain_get(const SpTerrain *t, int gx, int gz) {
    if (!t->heights) return 0.0f;
    if (gx < 0) gx = 0;
    if (gz < 0) gz = 0;
    if (gx >= t->width) gx = t->width - 1;
    if (gz >= t->height) gz = t->height - 1;
    return t->heights[gz * t->width + gx];
}
void sp_terrain_set(SpTerrain *t, int gx, int gz, float h) {
    if (!t->heights || gx < 0 || gz < 0 || gx >= t->width || gz >= t->height) return;
    t->heights[gz * t->width + gx] = h;
}
float sp_terrain_sample(const SpTerrain *t, float x, float z) {
    if (!t->heights) return 0.0f;
    float local_x = (x - t->origin_x) / t->cell_size;
    float local_z = (z - t->origin_z) / t->cell_size;
    int ix = (int)floorf(local_x), iz = (int)floorf(local_z);
    float fx = local_x - (float)ix, fz = local_z - (float)iz;
    float h00 = sp_terrain_get(t, ix, iz), h10 = sp_terrain_get(t, ix + 1, iz);
    float h01 = sp_terrain_get(t, ix, iz + 1), h11 = sp_terrain_get(t, ix + 1, iz + 1);
    float hx0 = h00 + (h10 - h00) * fx;
    float hx1 = h01 + (h11 - h01) * fx;
    return hx0 + (hx1 - hx0) * fz;
}
void sp_terrain_stamp(SpTerrain *t, float cx, float cz, float radius, float target_h, float blend) {
    if (!t->heights || radius <= 0.0f) return;
    int gx0 = (int)((cx - radius - t->origin_x) / t->cell_size); if (gx0 < 0) gx0 = 0;
    int gz0 = (int)((cz - radius - t->origin_z) / t->cell_size); if (gz0 < 0) gz0 = 0;
    int gx1 = (int)((cx + radius - t->origin_x) / t->cell_size); if (gx1 > t->width - 1) gx1 = t->width - 1;
    int gz1 = (int)((cz + radius - t->origin_z) / t->cell_size); if (gz1 > t->height - 1) gz1 = t->height - 1;
    for (int gz = gz0; gz <= gz1; gz++) {
        for (int gx = gx0; gx <= gx1; gx++) {
            float wx = t->origin_x + gx * t->cell_size, wz = t->origin_z + gz * t->cell_size;
            float dx = wx - cx, dz = wz - cz;
            float dist = sqrtf(dx * dx + dz * dz);
            if (dist > radius) continue;
            float falloff = 1.0f - (dist / radius);
            falloff = falloff * falloff * (3.0f - 2.0f * falloff);
            float cur = sp_terrain_get(t, gx, gz);
            sp_terrain_set(t, gx, gz, cur + (target_h - cur) * blend * falloff);
        }
    }
}
void sp_terrain_smooth(SpTerrain *t, int passes, float alpha) {
    if (!t->heights) return;
    size_t n = (size_t)t->width * (size_t)t->height;
    float *scratch = (float *)malloc(sizeof(float) * n);
    if (!scratch) return;
    for (int pass = 0; pass < passes; pass++) {
        for (int gz = 0; gz < t->height; gz++) {
            for (int gx = 0; gx < t->width; gx++) {
                float sum = 0.0f;
                for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) sum += sp_terrain_get(t, gx + dx, gz + dz);
                float cur = sp_terrain_get(t, gx, gz);
                scratch[gz * t->width + gx] = cur + (sum / 9.0f - cur) * alpha;
            }
        }
        memcpy(t->heights, scratch, sizeof(float) * n);
    }
    free(scratch);
}
