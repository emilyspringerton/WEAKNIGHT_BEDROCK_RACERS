# The ShankPit engine, first cut

Pulled out of SHANKPIT one game at a time; `racers/` (8 players, 1 car each) and `warforge/` (80 players, 29 vehicles) run on it. A game fills in one struct (`sp_game.h`) and gets a window, a dedicated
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
| `sp_track`, `sp_menu` | moved up from `racers/` when `warforge/` needed them: smoothing between snapshots, the menu list |
| `sp_terrain`, `sp_chassis` | `terrain.c`, and the four-wheel ground and wall code in `physics.h`, same arithmetic |

## Keeping it an engine

- `scripts/check_seam.sh` (in `make test`) fails if `engine/` says a racing or a war word, or a game touches SDL, GL, a socket or the other game.
- `tests/engine_test.c` runs a game of tag on it: no cars, no world, no window. If a racing change breaks that, something leaked.
- **Nothing moves into `engine/` until a second game needs it.** Still in `racers/`: the
  engine-note synth and the minimap, because `warforge/` turned out to want different ones.

## What the second game changed

Commands carry an aim (`aim_x`, `aim_y`) and the mouse is a device; 96 seats, and 96 people may arrive in the same instant; the
camera has near and far planes; lines, puffs, overlays and world-to-screen in `sp_draw`; a client that is welcomed but hears
nothing starts again. `--demo N` lets bot seat N play while you watch. None of it changed a lap time.

## Not here yet

Client-side prediction (you are carried on at your last speed, so a far server will feel late), lag compensation, delta snapshots
(one snapshot must fit 1200 bytes; `warforge/` sends the nearest and most overdue first), bit-exact simulation across machines (C libraries round `sinf` differently; replays or rollback
would need their own), loading models or textures, accounts, encryption. SHANKPIT itself does not use this code yet.
