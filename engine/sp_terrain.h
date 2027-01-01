/* sp_terrain.h -- a heightfield. From SHANKPIT packages/world/terrain.c and physics.h's stamp/smooth, arithmetic unchanged. */
#ifndef SP_TERRAIN_H
#define SP_TERRAIN_H

typedef struct {
    int width, height;
    float cell_size, origin_x, origin_z;
    float *heights;              /* NULL = no terrain */
} SpTerrain;

int sp_terrain_init(SpTerrain *t, int width, int height, float cell_size, float origin_x, float origin_z);
void sp_terrain_free(SpTerrain *t);
float sp_terrain_get(const SpTerrain *t, int gx, int gz);              /* clamped to the edge */
void sp_terrain_set(SpTerrain *t, int gx, int gz, float h);
float sp_terrain_sample(const SpTerrain *t, float x, float z);         /* bilinear; 0 without terrain */
void sp_terrain_stamp(SpTerrain *t, float cx, float cz, float radius, float target_h, float blend);
void sp_terrain_smooth(SpTerrain *t, int passes, float alpha);

#endif
