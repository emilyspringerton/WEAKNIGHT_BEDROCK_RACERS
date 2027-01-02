/* sp_world.h -- what things stand on and run into: a heightfield, a floor under it, and solid boxes. */
#ifndef SP_WORLD_H
#define SP_WORLD_H
#include "sp_terrain.h"

typedef struct { float x, y, z, w, h, d; } SpBox;      /* centre and full size */

typedef struct {
    SpTerrain terrain;
    float floor_y;               /* the ground where there is no terrain, and the lowest it can be where there is */
    const SpBox *boxes;          /* the game's own array */
    int box_count;
    float launch;                /* 0..1: how much of its climbing speed a body on wheels keeps when the ground drops away */
} SpWorld;

/* the bare ground, boxes not counted */
static inline float sp_world_ground(const SpWorld *w, float x, float z) {
    float h = w->terrain.heights ? sp_terrain_sample(&w->terrain, x, z) : w->floor_y;
    return h < w->floor_y ? w->floor_y : h;
}
#endif
