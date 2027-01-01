/* wf_map.h -- the battlefield: 2.4 km square, one unit to a metre. Turn it half round and it is the same field, so neither
 * side has the better ground. Built once, the same every time, and never changed: the server, every bot and the client read
 * the one copy. */
#ifndef WF_MAP_H
#define WF_MAP_H
#include "../engine/sp_world.h"

#define WF_FLAGS 5
#define WF_TREES_MAX 1800
#define WF_BOXES_MAX 400
#define WF_WATER_Y 0.0f

typedef struct { float x, y, z, h; } WfTree;      /* foot and height; the trunk is solid, the leaves are not */
typedef struct {
    SpWorld world;               /* terrain, and the boxes below */
    SpBox box[WF_BOXES_MAX];
    int boxes;
    WfTree tree[WF_TREES_MAX];
    int trees;
    float top;                   /* the highest ground */
} WfMap;

const WfMap *wf_map(void);
float wf_ground(float x, float z);                /* bare earth */
float wf_stand(float x, float z, float feet, float step);                     /* earth, or a box top no more than a step above the feet */
int wf_push(float *x, float *z, float feet, float step, float tall, float r); /* out of walls and trunks; 1 = it touched one */
/* How far along dir (unit) something solid is, up to len; len if nothing. */
float wf_ray(const float from[3], const float dir[3], float len);
int wf_clear(const float a[3], const float b[3]);                             /* can a see b */
void wf_runway(int team, float *x0, float *x1, float *z, float *half_width);
#endif
