# AI continuation context

This file is the shortest reliable entry point for an AI continuing the project.
Do not infer current runtime success from build success or static analysis.

## Read order

1. `docs/GAME_BUILD.md` — exact executable/SKU identity and hash gates.
2. `PROJECT_STATUS.md` — accepted, pending and rejected behavior.
3. The README in the component being changed.
4. `docs/KNOWN_ADDRESSES.md` and `docs/RESEARCH_NOTES.md` for native evidence.
5. Relevant files under `analysis/` for a paused investigation.

## Non-negotiable invariants

- Never add `Game.exe`, `.data`, `.dict`, `.dds`, `.bik`, `.xwb`, save data,
  dumps, Ghidra projects, generated DLLs/EXEs, or extracted/converted assets.
- Match the retail executable SHA-256 before using absolute addresses.
- Patch builders must preserve the source file and emit a separately named file.
- Runtime hooks must fail closed on an unsupported hash or failed byte guard.
- Preserve explicit rollback instructions.
- Describe static evidence, structural validation and visible runtime acceptance
  as three different confidence levels.
- Do not revive a rejected route without new evidence that addresses its known
  failure.

## Current architecture

The canonical executable is the NA English PE32 retail build with SHA-256
`E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A`.
The active runtime-development target is the V10 intro-skip derivative with
SHA-256 `4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6`.

`debug-menu/runtime_menu.cpp` is the main native overlay. It is a D3D9
proxy using MinHook and Dear ImGui. The source contains hash-gated addresses for
the actor pool, health, transitions, camera, CustomEffects, Mysterio Lab and the
staged Mysterio Kit.

The viewer and archive toolkit are read-only. The Playable Mysterio builder
uses the toolkit to transform user-supplied retail archives without shipping
them.

## Playable Mysterio continuation

Two related tracks exist and should not be confused:

1. `debug-menu/mysterio/build_prototype3.py` builds the stable visual carrier
   on Goblin2. The colored body and compact boss-shot transplant reached a
   playable level. The standalone glass dome and naive cape-chain remap were
   rejected because they crash or deform.
2. The `MYSTERIO KIT` page in `debug-menu/runtime_menu.cpp` is the
   active gameplay framework. It preserves Goblin2's player controller. The
   homing orb uses the compact Prototype 3S presentation; the teleport-dodge
   MVP calls the character position wrapper and has a cooldown.

Next safe work:

- Visibly accept the current orb and teleport direction/collision/distance.
- Prove the owner contract for Mysterio appear/disappear CustomEffects before
  attaching them to teleport.
- Capture/label remaining boss attacks through Mysterio Lab and Event Probe.
- Reimplement moves on player-owned targeting/damage/state paths; do not call
  boss AI or arena phase routines directly.
- Solve the dome as a real attachment or compatible rigid-skinned mesh, and
  retarget cape weights instead of collapsing cape bones.

## Debug-menu continuation

Accepted in game:

- F1 overlay lifecycle.
- F2 player-side invincibility.
- F3 enemy one-hit kill with correct attacker/target relationship checks.
- Read-only archive/viewer paths and Prototype 3 colored-body load.

Pending visible acceptance includes F4 multi-enemy kill, F5 native cutscene
exit, progression actions, final Nepal/Mysterio destination override,
over-the-shoulder camera, Event Probe user-driven capture, and current Mysterio
Kit visuals/teleport behavior. Keep UI labels honest until each test passes.

## Rejected routes to avoid repeating

- `SidekickOverride` is not present in this retail executable path.
- Redirecting the entire Mysterio boss archive to a player slot hangs loading.
- Registry flags named `Death Blow`, `Invincible Good Guys`, and
  `Infinite health for good guys` do not drive the live retail damage path.
- The old active-action observer did not identify Mysterio moves; use the
  CustomEffects dispatcher and animation record.
- Direct campaign transition to Playground lacks required initialization and
  crashes. The reconstructed Debug Start path still lacks the current-location
  object. See `debug-menu/research/spawn-research/PLAYGROUND_BLOCKER.md`.
- Calling boss-only dispatchers is not a playable move implementation.

## Definition of done

A gameplay feature is complete only when source/build checks pass, installation
is reversible, the exact binary hash is recorded, and the requested behavior is
observed in the actual game without a new regression.
