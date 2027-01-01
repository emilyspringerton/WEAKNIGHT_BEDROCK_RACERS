/* race_scenes.h -- the place a track is in, as an engine SpWorld. */
#ifndef RACERS_RACE_SCENES_H
#define RACERS_RACE_SCENES_H
#include "../engine/sp_world.h"

/* the scene ids race_tracks.prn uses (SHANKPIT's) */
enum { RACE_SCENE_STADIUM = 1, RACE_SCENE_CITY = 4, RACE_SCENE_RING = 8 };

int race_scene_load(SpWorld *w, int scene);     /* w starts zeroed; loading again replaces it */
void race_scene_free(SpWorld *w);
#endif
