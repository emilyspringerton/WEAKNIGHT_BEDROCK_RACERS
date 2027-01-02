# Two games on the ShankPit engine: Bedrock Racers and Warforge. `make` builds both, `make test` proves them,
# `make windows` cross-compiles them.
CC      ?= gcc
CFLAGS  ?= -O2
WARN    := -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Werror
B       := bin

ENGINE_CORE := engine/sp_main.c engine/sp_host.c engine/sp_net.c engine/sp_terrain.c
ENGINE_VIEW := engine/sp_client.c engine/sp_draw.c engine/sp_audio.c engine/sp_menu.c
RULES       := $(wildcard racers/rules/*.c)
GAME_CORE   := racers/racers.c racers/race_director.c racers/rally_car.c racers/race_scenes.c racers/race_lands.c $(RULES)
GAME_VIEW   := racers/race_view.c racers/race_hud.c racers/race_paint.c racers/race_paint_lands.c
WF_CORE     := warforge/warforge.c warforge/wf_sim.c warforge/wf_vehicles.c warforge/wf_map.c warforge/wf_wire.c warforge/wf_bot.c warforge/rules/wf_rules.c
WF_VIEW     := warforge/wf_view.c warforge/wf_hud.c warforge/wf_paint.c
HDRS        := $(wildcard engine/*.h racers/*.h racers/rules/*.h warforge/*.h warforge/rules/*.h)

SDL_CFLAGS  ?= $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL_LIBS    ?= $(shell pkg-config --libs sdl2 2>/dev/null || echo -lSDL2)
MINGW       ?= x86_64-w64-mingw32-gcc
SDL_MINGW   ?= sdl2_mingw
SAN         := -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined

.PHONY: all game server windows test seam rules clean
all: game server
game: $(B)/racers $(B)/warforge
server: $(B)/racers_server $(B)/warforge_server
windows: $(B)/BedrockRacers.exe $(B)/Warforge.exe

$(B)/racers: racers/main.c $(GAME_CORE) $(GAME_VIEW) $(ENGINE_CORE) $(ENGINE_VIEW) $(HDRS) | $(B)
	$(CC) $(WARN) $(CFLAGS) $(SDL_CFLAGS) $(filter %.c,$^) -o $@ $(SDL_LIBS) -lGL -lm
$(B)/racers_server: racers/main.c $(GAME_CORE) $(ENGINE_CORE) $(HDRS) | $(B)
	$(CC) $(WARN) $(CFLAGS) -DSP_HEADLESS $(filter %.c,$^) -o $@ -lm
$(B)/BedrockRacers.exe: racers/main.c $(GAME_CORE) $(GAME_VIEW) $(ENGINE_CORE) $(ENGINE_VIEW) $(HDRS) | $(B)
	$(MINGW) $(WARN) $(CFLAGS) -I$(SDL_MINGW)/include $(filter %.c,$^) -o $@ -static-libgcc -mwindows \
	    -L$(SDL_MINGW)/lib -lmingw32 -lSDL2main -lSDL2 -lopengl32 -lws2_32 -lm

$(B)/warforge: warforge/main.c $(WF_CORE) $(WF_VIEW) $(ENGINE_CORE) $(ENGINE_VIEW) $(HDRS) | $(B)
	$(CC) $(WARN) $(CFLAGS) $(SDL_CFLAGS) $(filter %.c,$^) -o $@ $(SDL_LIBS) -lGL -lm
$(B)/warforge_server: warforge/main.c $(WF_CORE) $(ENGINE_CORE) $(HDRS) | $(B)
	$(CC) $(WARN) $(CFLAGS) -DSP_HEADLESS $(filter %.c,$^) -o $@ -lm
$(B)/Warforge.exe: warforge/main.c $(WF_CORE) $(WF_VIEW) $(ENGINE_CORE) $(ENGINE_VIEW) $(HDRS) | $(B)
	$(MINGW) $(WARN) $(CFLAGS) -I$(SDL_MINGW)/include $(filter %.c,$^) -o $@ -static-libgcc -mwindows \
	    -L$(SDL_MINGW)/lib -lmingw32 -lSDL2main -lSDL2 -lopengl32 -lws2_32 -lm

test: seam $(B)/engine_test $(B)/rally_car_test $(B)/race_test $(B)/net_race_test $(B)/warforge_test
	$(B)/engine_test
	$(B)/rally_car_test
	$(B)/race_test
	$(B)/net_race_test
	$(B)/warforge_test
$(B)/engine_test: tests/engine_test.c engine/sp_host.c engine/sp_net.c $(HDRS) | $(B)
	$(CC) $(WARN) $(SAN) $(filter %.c,$^) -o $@ -lm
$(B)/rally_car_test: tests/rally_car_test.c racers/rally_car.c racers/rules/rally_rules.c engine/sp_terrain.c $(HDRS) | $(B)
	$(CC) $(WARN) $(SAN) $(filter %.c,$^) -o $@ -lm
$(B)/race_test: tests/race_test.c racers/race_director.c racers/rally_car.c racers/race_scenes.c racers/race_lands.c $(RULES) engine/sp_terrain.c tests/pinned_math.h $(HDRS) | $(B)
	$(CC) $(WARN) $(SAN) -include tests/pinned_math.h $(filter %.c,$^) -o $@ -lm
$(B)/net_race_test: tests/net_race_test.c $(GAME_CORE) engine/sp_host.c engine/sp_net.c engine/sp_terrain.c $(HDRS) | $(B)
	$(CC) $(WARN) $(SAN) -DSP_HEADLESS $(filter %.c,$^) -o $@ -lm
$(B)/warforge_test: tests/warforge_test.c $(WF_CORE) engine/sp_host.c engine/sp_net.c engine/sp_terrain.c $(HDRS) | $(B)
	$(CC) $(WARN) $(SAN) -DSP_HEADLESS $(filter %.c,$^) -o $@ -lm

seam:
	scripts/check_seam.sh
rules:
	scripts/gen_rules.sh racers
	scripts/gen_rules.sh warforge
$(B):
	mkdir -p $(B)
clean:
	rm -rf $(B)
