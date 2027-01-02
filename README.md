# WEAKNIGHT: BEDROCK RACERS and WARFORGE

Two games on the **ShankPit engine** (`engine/`), in one repo while the engine is being worked out:

- **Bedrock Racers** (`racers/`): rally racing for up to eight on six tracks, in cars with real gearboxes. ShankPit's Bedrock
  Racers mode on its own.
- **Warforge** (`warforge/`): 40 on 40, five flags, 2.4 km of hills and river, with infantry, jeeps, tanks, planes and
  helicopters. In the spirit of Battlefield 1942.

In both, a server owns the game, bots fill the empty seats, and single player is the same thing in one process.

```bash
sudo apt install libsdl2-dev libgl1-mesa-dev
make            # bin/racers and bin/warforge, and a _server of each (no window, no SDL)
make test       # cars, races, the war, network, engine, and the line between engine and game
bin/warforge
bin/racers
```

On Windows, take the client zip from Releases and run `Warforge.exe` or `BedrockRacers.exe`.

## Warforge

Hold flags. Every death costs your side a ticket, and the side with fewer flags bleeds more; at zero the round is lost. You
deploy at your base or any flag you hold, as a rifleman, rocketeer, engineer (the wrench repairs) or scout.

| | On foot | Jeep, tank | Plane | Helicopter |
|---|---|---|---|---|
| Move | W A S D, Shift sprint, Space jump | W S drive, A D steer | W S throttle | Space up, C down, W A S D lean |
| Mouse | aim | the gun | where the nose goes | where the nose goes |
| Left / right button | fire / zoom | fire / zoom | guns / bomb | rockets |
| 1, 2, R | weapon, reload | | | |
| E, F | get in | get out, change seat | bail out (there is a parachute) | get out, change seat |

Tab shows the scores, M the big map. To take off: hold W down the strip, then look up.

```bash
bin/warforge_server serve --bots 79        # a server on UDP 6978
bin/warforge join HOST
```

## Bedrock Racers

| | Keyboard | Pad |
|---|---|---|
| Gas / brake, then reverse | W / S | RT / LT |
| Steer | A / D | left stick |
| Handbrake | Space | A |
| Gear up / down (touch it and the box is yours) | E / Q | RB / LB |
| Clutch (touch it and the car can stall) | C | right stick back, or X |
| Back on the track | R | Y |

**Modes:** circuit, elimination, time trial, practice. **Tracks** (`--track`):

| | |
|---|---|
| `stadium` Stadium Dirt | ShankPit's dirt loop |
| `ring` Tarmac Ring | flat walled ring, half as big again as ShankPit's and nothing on the racing line |
| `city` City Circuit | ShankPit's city streets |
| `pass` Eagle Pass | up a mountain through two hairpins, gravel over the snowy top, and a fast way down |
| `dust` Dust Bowl | wide desert sweepers with four jumps |
| `docks` Night Docks | square corners between container stacks, then the length of the quay, in the dark |

```bash
bin/racers_server serve --track stadium --mode circuit --bots 5     # a server on UDP 6977
bin/racers join HOST                                                # race on it
bin/racers_server bots HOST --count 3                               # bots, from any machine
```

## How it is put together

- `engine/` runs a game and does not know which. Its contract is one header, `engine/sp_game.h`; see `engine/README.md`.
- `racers/` and `warforge/` are the games: rules, world, bots, view. They never touch SDL, GL, a socket, or each other.
- `racers/rules/` and `warforge/rules/` are every decision (grip, gears, damage, tickets, how good the bots are), generated from
  PARENA by `make rules`. Change the `.prn`: `PARENA/stdlib/shankpit/` for the racers, `racers/rules/brr_tracks.prn` for their
  tracks, `warforge/rules/wf_rules.prn` for the war.

## What is proven and what is not

- `tests/race_test.c` holds the same bots in the same cars to ShankPit's own results, tick for tick, on the two
  tracks that are still the same road in both, and has six bots finish a race on each of the others without being put back.
- `tests/warforge_test.c` drives a tank, a plane and a helicopter, takes a flag, ends a round, feeds the client 60,000 damaged
  packets, and runs eighty bots for three minutes over real sockets, all under ASan and UBSan.
- Run by machine: Linux clients and servers, the Windows clients under Wine, keyboard (and, in Warforge, mouse) from the menu
  into the game, and joining a server over UDP.
- **Not yet, for either game:** played by a person, tried with a physical pad, heard on real speakers, played over the internet,
  or timed on a real graphics card. There is no client-side prediction or lag compensation, so a distant server will feel late.
  There are no accounts; anyone who can reach a server can join.
- **Warforge in particular:** eighty is tested with bots, not people. Bot pilots fly but rarely kill anything. Nothing stops you
  sitting outside the enemy base, and the server tells every client where everyone is, so a modified client could cheat.
- The Bazel targets for `engine/`, `racers/`, `warforge/` and `tests/` have not been built; `make` and CI are the builds that run.

## Older builds in this repo

`apps/` and `packages/` are the 2026-08 prototype (voxel terrain from `worldapi`, IDUNA login, the gearbox bike). It still
builds in CI and shares no code with the above. The pitch it was working toward is below; the plan is `docs/NORTHSTAR.md`.

<details><summary>Prototype status (2026-08-04) and the original vertical-slice spec</summary>

## Current Status (2026-08-04)

Real, phased plan lives in [`docs/NORTHSTAR.md`](docs/NORTHSTAR.md) (golden-indexed) — the pitch
below is the long-term destination, not the current build order. **Shipped and live-verified:**
Phase 0 (real vehicle, server-authoritative, on real `worldapi`-generated voxel terrain), a real
handbrake (locked-wheel decel + drift-tier turning), Xbox controller support (pressure-sensitive
triggers, analog steer), an 8-slot bot match (1 human + 7 real autonomous bots, each
independently pathing via `racer_bot_drive_toward`), and a second selectable circuit: `--track
stadium` (both server and client) drives SHANKPIT's own real coliseum/dirt-track map, ported
verbatim (`packages/common/racer_track_stadium.h`) as a self-contained deterministic heightfield
generator rather than a second voxel engine — see that file's own doc comment. Not started: Phase
1 (real F1-tier physics, destructible terrain), Phase 2 (real multiplayer sync), Phase 3+
(emergent systems). See `EMILY/BACKLOG.md` for the full real verification trail behind each of
these.

---

Love it. Let’s treat this like a real studio vertical slice with **hard acceptance criteria** and a **Definition of Done** that forces the game to be fun, fast, and technically real — not a tech demo.

I’ll structure this like a professional product + gameplay spec.

---

# 🏎️ WEAKNIGHT: BEDROCK RACERS

## Vertical Slice 0 — Acceptance Criteria & Definition of Done

### 🎯 Core Goal of Vertical Slice 0

Prove that:

> A voxel Bedrock-backed world can support **high-speed physics gameplay (F1-tier), destructible environments, emergent systems, and multiplayer-scale infrastructure** — while being genuinely fun.

If this slice works:

👉 WEAKNIGHT can scale
👉 DragonsNShit MMO is viable

---

# ✅ REQUIRED SYSTEMS (From Our Discussions)

Vertical Slice 0 must include:

### World & Tech

* Chunk-based voxel world (Bedrock backend)
* Destructible trees & terrain (raycast + block updates)
* Simplified voxel streaming to C client
* Real-time physics interactions

### Gameplay Layers

* High-speed racing (F1-inspired handling)
* Survival elements (resources, damage, destruction)
* Build macros (Fortnite-style instant structures)
* Vehicles (at least: F1 car + basic offroad)

### Emergent Systems (from sim crystal work)

* Real boids-style flocking NPCs/traffic/agents
* Trade routes (pheromone/heatmap based)
* Power grid cascades
* Self-healing infrastructure
* Evolving faction traits

### Multiplayer Readiness

* Community-run servers
* Deterministic world sync
* No hard-coded singleplayer hacks

---

# 🏁 F1 SYSTEM — SPECIAL FOCUS (Red Bull / Max Verstappen Standard)

This is the flagship feature.

It must be:

> Easy to drive at low speed
> brutally hard to master at high speed

---

## 🏎️ F1 Handling Acceptance Criteria

### Physics Model MUST Include:

✅ Tire grip curves (not binary traction)
✅ Downforce scaling with speed
✅ Braking zones with lock-up risk
✅ Slip angle behavior
✅ Momentum conservation

### Player Experience Targets:

At low speed:

* feels stable
* easy to control

At high speed:

* twitchy
* requires precision
* mistakes are punished

### Track Interaction:

* terrain deformable
* destructible obstacles
* dynamic debris affecting racing line

### “Max Verstappen Test” (Internal Rule)

The F1 system must:

✔ Reward aggressive optimal racing lines
✔ Allow insane recovery saves
✔ Punish sloppy inputs

And simultaneously:

✔ Feel exhilarating
✔ Be unforgiving

If testers say:

> “This is hard but I want to go faster”

You passed.

If they say:

> “This feels floaty”
> or
> “This feels like Mario Kart”

You failed.

---

# 📦 Vertical Slice 0 — CONTENT SCOPE

Must ship with:

### 🗺️ One Biome Arena

Includes:

* trees (destructible)
* hills
* power structures
* simple roads
* trade route NPC movement

### 🏎️ Two Vehicles

1. F1 Racer (flagship)
2. Utility Vehicle (slower, tougher)

### 🧱 Build Macros

At least:

* ramp
* wall
* tower

Instant placement using collected resources.

---

# 🧠 Emergent Systems Acceptance Criteria

## 🐦 Boids Flocking

Must:

* avoid obstacles
* cluster naturally
* split under stress
* reform over time

Examples:

* traffic flow
* NPC caravans
* wildlife

No random wandering allowed.

---

## 📦 Trade Routes

Must:

* emerge organically
* strengthen with use
* decay when disrupted

Destroying a route must:

👉 affect economy
👉 affect faction strength

---

## ⚡ Power Grid Cascades

Must:

* propagate failures
* create chain reactions
* force rebuild behavior

Example:

Destroy station → city darkens → trade slows → faction weakens

---

## 🏗️ Self-Healing Cities

Must:

* rebuild after damage
* prioritize vital systems first
* adapt layouts over time

Not scripted.

Driven by resource + agent behavior.

---

## 🧬 Evolving Factions

Each faction must:

* adapt traits over time
* respond to player actions

Examples:

* more aggressive
* more defensive
* tech-focused
* trade-focused

Traits must influence:

* NPC behavior
* resources
* building style

---

# 📋 DEFINITION OF DONE (Vertical Slice 0)

Vertical Slice 0 is DONE when:

---

### 🎮 Gameplay

✅ Player can:

* drive F1 car at extreme speed
* destroy terrain/trees
* build structures instantly
* interact with world systems

✅ Racing feels:

* physically grounded
* skill-based
* intense

---

### 🌍 World

✅ Chunk streaming works live
✅ Destruction syncs across clients
✅ No visual desync corruption

---

### 🧠 Systems

✅ Boids flocking visible in-world
✅ Trade routes emerge over time
✅ Power failures cascade
✅ Cities rebuild dynamically
✅ Factions adapt traits

---

### 🌐 Multiplayer

✅ Community server can host match
✅ Clients connect without hacks
✅ World stays consistent

---

### 🚫 Non-negotiables

❌ No fake animations hiding lack of physics
❌ No scripted “emergence”
❌ No hard-coded paths
❌ No singleplayer shortcuts

Everything must be real systems.

---

# 🧪 Performance Targets

Minimum:

* 60 FPS client during racing
* chunk updates < 50ms visible delay
* stable with 20+ agents

Stretch:

* 120 FPS racing
* 50+ agents
* large destruction events

---

# 📈 Success Criteria (Business + Fun)

Vertical Slice 0 succeeds if:

✔ People replay races voluntarily
✔ People experiment with destruction
✔ Emergent behaviors surprise testers
✔ Racing becomes skill-based competition

Bonus if:

✔ People start hosting servers themselves

---

# 🧭 Long-Term Alignment Check

If Vertical Slice 0 works:

➡ WEAKNIGHT scales naturally
➡ DragonsNShit MMO becomes feasible

If it doesn’t:

You fix systems now before MMO scope.

---

# 🏆 Final Philosophy

WEAKNIGHT is not:

❌ a Minecraft clone
❌ a Fortnite clone
❌ a racing game only

It is:

✅ a systems-driven sandbox
✅ high-speed skill gameplay
✅ emergent world simulation

with community at the core.

*CLEAN BUILDS FIRST*

</details>
