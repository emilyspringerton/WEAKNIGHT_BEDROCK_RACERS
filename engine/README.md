# The ShankPit engine, first cut

Pulled out of SHANKPIT one racing game at a time. A game fills in one struct (`sp_game.h`) and gets a window, a dedicated
server, single player and bots that are real network clients.

```c
const SpGame MY_GAME = { .name = "MY GAME", .version = 1, .default_port = 7000, .max_players = 8,
                         .tick_ms = 16, .snapshot_every = 2, .sim = &SIM, .bot = &BOT, .view = &VIEW };
int main(int argc, char **argv) { return sp_main(&MY_GAME, argc, argv); }
```

| The game supplies | It is | It may use |
|---|---|---|
| `SpSim` | the authoritative world: join, leave, command, tick, snapshot | `sp_world.h`, `sp_terrain.h`, `sp_chassis.h` |
| `SpBot` | a player that is not a person: snapshot in, command out | the same |
| `SpView` | what one person sees and hears: menu, input, camera, world, HUD, sound | `sp_draw.h`, `sp_input.h`, `sp_audio.h` |

The three never share memory, even in single player. They meet only through `SpCmd` going up and snapshot bytes coming down.

| File | From SHANKPIT |
|---|---|
| `sp_host` | the `--race` server loop: wall-clock ticks, seats, broadcast. New: sessions have tokens |
| `sp_net` | the UDP client in `apps/racebot`, now the one client everything uses |
| `sp_client`, `sp_input`, `sp_audio` | new and small; they replace the lobby's 23,000-line `main.c` for this job |
| `sp_draw`, `sp_font` | `race_client.c`'s helpers and the 5x7 font, behind calls that do not mention GL |
| `sp_terrain`, `sp_chassis` | `terrain.c`, and the four-wheel ground and wall code in `physics.h`, same arithmetic |

## Keeping it an engine

- `scripts/check_seam.sh` (in `make test`) fails if `engine/` says a racing word or `racers/` touches SDL, GL or a socket.
- `tests/engine_test.c` runs a game of tag on it: no cars, no world, no window. If a racing change breaks that, something leaked.
- **Nothing moves into `engine/` until a second game needs it.** Waiting in `racers/` for that day: smoothing between
  snapshots (`race_view.c`), the engine-note and beep synths (`engine_dsp.h`), the menu list, the minimap.

## Not here yet

Client-side prediction (your car is carried on at its last speed, so a far server will feel late), delta snapshots (one
snapshot must fit 1200 bytes), bit-exact simulation across machines (C libraries round `sinf` differently; replays or rollback
would need their own), loading models or textures, accounts, encryption. SHANKPIT itself does not use this code yet.
