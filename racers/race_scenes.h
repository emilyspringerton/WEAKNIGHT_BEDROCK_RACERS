/* race_scenes.h -- the place a track is in, as an engine SpWorld. */
#ifndef RACERS_RACE_SCENES_H
#define RACERS_RACE_SCENES_H
#include "../engine/sp_world.h"

/* the scene ids race_tracks.prn uses (SHANKPIT's), then brr_tracks.prn's own */
enum { RACE_SCENE_STADIUM = 1, RACE_SCENE_CITY = 4, RACE_SCENE_RING = 8, RACE_SCENE_PASS = 100, RACE_SCENE_DUST = 101, RACE_SCENE_DOCKS = 102 };

int race_scene_load(SpWorld *w, int scene);     /* w starts zeroed; loading again replaces it */
void race_scene_free(SpWorld *w);
#endif
