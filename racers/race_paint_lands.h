/* race_paint_lands.h -- what race_paint.c and race_paint_lands.c lend each other. */
#ifndef RACERS_RACE_PAINT_LANDS_H
#define RACERS_RACE_PAINT_LANDS_H
#include "race_view.h"

void race_paint_land(const SpWorld *w, const RaceTrack *t);              /* Eagle Pass, Dust Bowl, Night Docks */
int race_is_night(int scene);
SpColor race_mix(SpColor a, SpColor b, float k);
float race_speck(float x, float z);                                      /* 0..1, one value to a cell */
void race_flat(float x0, float z0, float x1, float z1, float y, SpColor c);
#endif
