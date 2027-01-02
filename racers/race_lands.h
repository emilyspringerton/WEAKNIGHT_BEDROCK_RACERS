/* race_lands.h -- the places only Bedrock Racers has: land built round a road, and what stands on it. */
#ifndef RACERS_RACE_LANDS_H
#define RACERS_RACE_LANDS_H
#include "../engine/sp_world.h"
#include "race_scenes.h"

int race_land_load(SpWorld *w, int scene);                  /* race_scene_load calls this; 0 = not one of these */
const SpBox *race_land_far(int scene, int *count);          /* scenery no car can reach: to look at, not to hit */
float race_land_noise(float x, float z);                    /* 0..1, smooth, about one hill to a unit */
#endif
