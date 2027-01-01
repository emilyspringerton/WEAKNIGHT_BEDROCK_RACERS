#ifndef SP_HEADLESS
#include <SDL2/SDL_main.h>
#endif
#include "../engine/sp_game.h"
extern const SpGame BEDROCK_RACERS;
int main(int argc, char **argv) { return sp_main(&BEDROCK_RACERS, argc, argv); }
