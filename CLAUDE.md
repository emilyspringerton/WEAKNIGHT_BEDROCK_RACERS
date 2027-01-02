# WEAKNIGHT_BEDROCK_RACERS

## Mission

**Racer first** (founder, 2026-08-28 pivot: "bedrock racers is a racer first"). A from-scratch,
PARENA-embedded-from-day-one racing game — city-scale map, two tuned vehicle classes (crisp
gear-shifting handling), real 8-player networked matches — built with `SHANKPIT_CONSTRUCT.txt`
(a real, much-earlier, pre-EINHORN-rebrand SHANKPIT snapshot, pulled into this repo by CI's
"source construct step") as the *reference* for map/physics/game-type feel, not as ported code.
Third-person combat and the arena/MOBA card mode both existed in that older build too; combat is
explicitly deferred/dropped, the card mode is a later optional mode, not the near-term focus.
Emergent-systems scope from the original pitch (boids, trade routes, power grids, factions) is
still real and still deferred, unchanged by this pivot.

**Real, phased plan — see `docs/NORTHSTAR.md` before writing any gameplay code.** The "PIVOT
(2026-08-28)" section at the top of that doc is the current, authoritative direction and
supersedes the original Phase 0-3 sequencing below it (kept for history, not deleted).

## Current games (2027-01-01): `engine/` + `racers/` + `warforge/`

Start here; most of what follows describes the earlier prototype in `apps/` and `packages/`.

- `engine/` is the ShankPit engine's first cut and must not know what game it runs. `racers/` and `warforge/` are games and must
  not touch SDL, GL, sockets or each other. `scripts/check_seam.sh` enforces both. Read `engine/README.md` before moving anything across.
- `make test` before every commit. `tests/race_test.c` pins lap times to SHANKPIT's tick for tick; a change that moves them is
  a handling change and needs to say so. Only the stadium and the city are pinned; the other tracks are this game's own.
- Rules are PARENA: edit `PARENA/stdlib/shankpit/{rally_rules,race_rules,race_tracks,racebot_rules,rally_audio_rules}.prn`, then
  `make rules`. SHANKPIT generates from the same files. Never edit what is generated in `racers/rules/`.
  Tracks are the exception: `racers/rules/brr_tracks.prn` is the game's track list and is edited here (SHANKPIT has no scenery
  for them). A new one needs a scene in `race_lands.c`, a look in `race_paint_lands.c`, a name in `race_track.h`. Warforge's rules are in this repo:
  `warforge/rules/wf_rules.prn`; the `.c` and `.h` beside it are generated.
- Warforge (40 on 40, founder 2027-01-01, first called Battleforge) shares this repo while the engine is being worked out. If a
  packet's layout changes, change `WF_VERSION`/`RACE_VERSION`. `bin/warforge --play --bots 79 --demo 4` shows a bot's war.

## Build

**Bazel** (`bazel build //...`) — the real dependency-graph build, same pattern
PARENA/ECOWAR/REDGARDEN's own `MODULE.bazel`/`BUILD.bazel` setup already establishes in this
monorepo (founder, 2026-08-28: "make sure the whole thing is built with bazel"). A binary
declares its real deps (`//packages/common:common_headers`, `//packages/simulation:bike_gear`);
a new PARENA mod landing and getting missed in one of several hand-maintained build-path scripts
— the exact bug class ECOWAR's own CHANGELOG documents hitting twice — is structurally
impossible once it's a real Bazel dep, not something to remember. `.github/workflows/ci.yml`'s
own plain `gcc` invocations stay as the fast CI path (same relationship PARENA's own Makefile has
to its Bazel build), not replaced.

## Status

**Phase 0 (single-vehicle arcade prototype) shipped 2026-08-04** — real UDP server + SDL2/GL
client, live-verified server-authoritative movement on real `worldapi` heightmap terrain. See
`docs/NORTHSTAR.md`'s own "What Phase 0 already proved" note: the terrain-sourcing decision this
proved stands unchanged, but the single-vehicle arcade model and Phase 0's own netcode are being
superseded by the 2026-08-28 pivot's Phase A (city + two real vehicle classes, PARENA-first,
built fresh rather than grown from Phase 0's code) — not because Phase 0 failed, but because the
newly-found `SHANKPIT_CONSTRUCT.txt` reference is a strictly better starting feel (real gear
shifting, two vehicle archetypes, a real city map) to build the racer-first direction on top of.

Pivot work itself (Phase A onward) is freshly scoped as of this session — not started yet past
this NORTHSTAR/CLAUDE.md documentation pass. See `EMILY/BACKLOG.md` SECTION (pivot entry, same
date) for the live tracking.

## Reused, not reinvented

- **Voxel terrain**: `GoblinFoxDragon/apps2/server-go` + `GoblinFoxDragon/server/worldapi` — real,
  already-deployed Bedrock-protocol chunk/heightmap generation. Do not build a second, parallel
  voxel engine; extend or call into this one. Unchanged by the 2026-08-28 pivot.
- **Netcode target shape**: `shankpit-460`'s own *current*, more hardened server-authoritative UDP
  core (fixed-tick, snapshot broadcast, client-side prediction/reconciliation, HMAC connect-ticket
  auth) is the shape to grow this repo's own wire protocol toward (`docs/NORTHSTAR.md` Phase B) —
  reference, not a literal fork/shared build; see the pivot's own "separate whole build" call.
- **PARENA** — embedded deep into the gameplay/decision-logic core from day one (`docs/
  NORTHSTAR.md` Phase A/C), not bolted on later. Follows `ECOWAR`'s own precedent as the first mod
  to do real PARENA decision logic rather than just a trigger.
- **`SHANKPIT_CONSTRUCT.txt`** (this repo, root) — the real reference snapshot for map/physics/
  game-type/power-up feel; see `docs/NORTHSTAR.md`'s PIVOT section for the concrete citations
  (line numbers) into it. Reference to build against, not code to port verbatim.

## Related Repos

- `GoblinFoxDragon` — source of the real voxel/Bedrock backend (`apps2/server-go`,
  `server/worldapi`) this repo calls into for terrain.
- `SHANKPIT` / `shankpit-460` — source of `SHANKPIT_CONSTRUCT.txt` (the pre-EINHORN reference
  build this pivot is grounded in) and of the current, more hardened netcode pattern Phase B
  targets.
- `PARENA` — the language embedded deep into this repo's own gameplay/decision-logic core,
  per the 2026-08-28 pivot.
- `ECOWAR` / `REDGARDEN` — `ECOWAR`'s 16-card PARENA-driven decision logic is the direct precedent
  for Phase C/D's own PARENA-in-core approach; `REDGARDEN`'s `apps/arena`/`apps/arena_server` are
  a tentative, not-yet-committed Phase E cross-pollination candidate.
- `EMILY` — RSI loop / backlog coordination for cross-repo work.

## Founder Real-Time Direction

Whenever the founder gives real-time direction — a new ask, a correction, a "can we also..." —
route it through `emily observe -s info "Founder real-time: <summary>"` first, even if it isn't
this repo's usual domain, then sprint-plan it into `EMILY/BACKLOG.md` (`emily backlog curate`,
scoped into a real SECTION/sub-item, not just a one-line log), and only then implement. See
`EMILY/docs/THE_EMILY_WAY.md` Principle 18 ("Pave the Cow Paths").

## README Reality — SAGA reconciliation (standing instruction, monorepo-wide)

Founder real-time, 2026-09-18: if a change of yours **substantially changes the claim of this project's core README**,
then per SAGA protocols (`EMILY/docs/SAGA_SYSTEM_AUDIT_2026-07-18.md`, HQ-SPEC-DOC-102: intent ↔ claim ledger ↔ reality)
you **must update `README.md` in the same unit of work** so it reflects current reality. The README is the project's public
claim; it must not lag behind the code.

- **When it applies:** a capability is added or removed; status moves ("design only" → "working", "planned" → "shipped");
  the stack, build, run or install steps change; a claim in the README is now false or stale; or you add a **meaningful,
  genuinely interesting piece of kit** (a new tool, engine capability, protocol, pipeline, game system). For that last case
  especially: put it in the README — what it is, how to run it, and its honest status and limits.
- **When it does not:** ordinary fixes, refactors and small features that leave the README's claims true.
- **How:** re-read the README against what you just changed; fix or delete stale lines (including "not built yet" notes that
  are now built); verify any new claim by actually running it, and mark anything untested as untested; commit the README
  with (or immediately after) the change, and mention it in the CHANGELOG entry.

## Frame-Break Reframing

Founder-sourced prompting technique (REDGARDEN/NORTHSTAR.md §28, full origin in
REDGARDEN/docs2/MULTI_AGENT_RD_RESEARCH_NOTES.md §5): given a request, name the underlying
structural/systemic pattern it's one instance of — one level of abstraction up — as an added
lens during planning/triage/judgment calls. Use it to spot the general case behind a specific
ask. It augments judgment, it does not replace doing the work: direct, concrete execution of
the literal task asked for still happens every time.

## Commit Protocol (standing instruction)

Always commit and push completed work immediately — don't wait to be asked. This is the default
for every repo in this monorepo.

Every commit — human-written or produced by automated code paths (git-commit helpers in emily-agent, emily.cli, IDUNA handlers, etc.) — must carry the active `emily session` fingerprint as a `session: <tag>` trailer (blank line, then the trailer). This was silently missing from several independently-implemented automated commit helpers across the monorepo until an audit on 2026-08-10 (founder, real-time: "where in the fuck is my llm session id anywhere"). If you add a new automated git-commit code path anywhere, wire in the session tag the same way — don't assume an existing helper already does it.

## Core Deps Are PARENA-First (standing, monorepo-wide)

Founder real-time, 2026-10-01: *"always implement core deps in PARENA — when core deps are missing
always implement the core deps in PARENA first."*

- **When a core dependency is missing** (a codec, a protocol client, an inference engine, a
  parser, a data structure — anything this repo's own functionality stands on), implement it in
  PARENA (`PARENA/stdlib/...`) **first**, before building the feature that needs it. Deps first,
  feature second.
- **If PARENA itself can't express the dep yet**, that gap is the real first task: fix or extend
  PARENA (compiler, emitter, or stdlib), with tests, then build the dep on top. Don't route around it.
- **Third-party tools/binaries are stopgaps, not the answer.** Shelling out to or FFI-binding an
  existing tool is allowed only to unblock a demo, and must be labeled as a stopgap in the code and
  in `EMILY/BACKLOG.md` with a PARENA replacement item. (Example: Piper via subprocess for
  MODE_TYLER TTS, 2026-10-01 — stopgap; the PARENA-native synthesis stack is the real work.)
- **Not a license to reimplement the OS.** Core deps = what the product's own behavior depends on.
  Compilers, kernels, system libraries and the like stay as-is; a repo's own CLAUDE.md may record a
  considered, specific exception (same standard as the LZ4 compression convention).
