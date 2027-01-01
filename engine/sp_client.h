#ifndef SP_CLIENT_H
#define SP_CLIENT_H
#include "sp_game.h"
/* host NULL = open on the menu. args also carries the dev switches: --play (skip the menu), --demo N (a bot of seat N drives for you),
 * --shot FILE.bmp --after SECONDS (save a picture and quit). */
int sp_client_run(const SpGame *g, const char *host, int port, const SpArgs *args);
#endif
