# Playable Mysterio research mod

This directory is the Mysterio feature area of the general `debug-menu`
subsystem. Archive/carrier builders live here; the shared playable framework UI
and runtime hooks are implemented in the parent `runtime_menu.cpp` under the
`MYSTERIO LAB` and `MYSTERIO KIT` sections.

## Prototype 0: native sidekick override

This first runtime probe uses the retail game's existing `SidekickOverride`
configuration hook. It changes only:

`Game Files/Spider-Man - Friend or Foe/ini/characters.ini`

The enabled line is:

```ini
SidekickOverride=mysterio
```

The original file had this disabled example instead:

```ini
# SidekickOverride=blackcat
```

Original `characters.ini` SHA-256:

`B15E7E3CC023850563BA1D887C6E533D267E5188389FF09FD81C994EFEF42D46`

## Expected test

1. Start the game normally.
2. Enter a level that normally permits a sidekick.
3. Observe whether Mysterio loads in the sidekick slot.
4. Check whether he is visible, animated, controllable after switching, and
   capable of basic movement and attacks.
5. Record any crash point, frozen loading screen, missing model, T-pose, or
   other abnormal behavior.

## Rollback

Replace `SidekickOverride=mysterio` with `# SidekickOverride=blackcat`.

No `.data`, `.dict`, executable, save, or audio file is modified by this
prototype.

## Control test

The Mysterio override did not produce a sidekick in the first runtime test.
The active line was temporarily changed to the game's documented control:

```ini
SidekickOverride=blackcat
```

If this forces Black Cat, the configuration hook works and `mysterio` is being
rejected as an unregistered sidekick character. If it does not, the hook is
not active in this retail execution path or the tested level suppresses it.

The Black Cat control also failed. Static inspection found no
`SidekickOverride` key in this exact executable, so the original configuration
was restored.

## Prototype 1: Black Cat slot redirect

`build_prototype1.py` creates a separate executable named
`Game.PlayableMysterio.P1.exe`. It does not overwrite `Game.exe`.

The patch changes the retail character resource-name entry `blackcat` to
`mysterio`. Both names occupy exactly eight bytes, so no executable layout or
pointer changes are required. The builder is hash-gated to the supplied
`Game.exe` and verifies the expected bytes before writing anything.

Runtime test: launch the P1 executable, select Black Cat as the sidekick, and
enter a normal level. Black Cat is the temporary carrier slot for Mysterio.

Result: selecting Black Cat reached an endless loading screen. This proves the
redirect was active but character construction did not complete.

## Prototype 2: root identity adaptation

`build_prototype2.py` preserves the original `mysterio.data` under
`debug-menu/mysterio/originals`, builds a modified copy, and installs it for
the test. It changes only three guarded, equal-length identity strings:

- `Mysterio` to `BlackCat` at `0xCF00C`
- `mysterio` to `blackcat` at `0xFD03C`
- `Mysterio` to `BlackCat` at `0xFFC34`

No archive length or dictionary offset changes. `restore_originals.py` restores
the preserved retail archive after testing.

Result: Prototype 2 also reached an endless loading screen. The retail archive
was restored and its SHA-256 was reverified as
`9901F47C6BA06E6B417B18F5A97340E946E1099622EF1BAC06D93A308451D756`.

## Current conclusion

Redirecting an entire boss archive into a playable slot is insufficient. The
game reaches the archive but cannot finish constructing the sidekick. Further
work must keep a real playable character's controller and gameplay graph while
transplanting only compatible Mysterio presentation resources such as mesh,
skeleton, materials, and selected effects.

The supplied `art/characters/edit` files are byte-identical renamed retail
archives (Nick Fury as Blade, Goblin2 as Green Goblin, and Sandman as Rhino).
They are useful evidence of earlier swap experiments but contain no internal
adaptation that resolves this problem.

## Native mesh research

The toolkit now decodes the primary PC model structures and exports Mysterio's
native geometry to `exports/mysterio_group0.obj`. The export contains seven
resolved submeshes, 2,561 vertices, and 3,036 non-degenerate faces. Green
Goblin's comparison model was also exported successfully.

Green Goblin is the strongest semantic carrier rig. All 53 of his core bones
exist in Mysterio's 68-bone skeleton. Mysterio adds 14 cape-chain bones and
`spine3`.

Position, normal, packed bone-index, and float-weight streams are identified.
The fixed 64-entry local bone palette is now mapped. The primary Mysterio model
uses only palette entries 0 through 31; its cape chain is not used by this
rendered group. Every active influence exists in Goblin2 except `spine3`, which
Prototype 3 deliberately maps to `spine2`.

## Prototype 3: model-only Goblin2 carrier

`build_prototype3.py` keeps Goblin2's playable controller, scripts, skeleton,
animations, and archive layout. It transplants only Mysterio's primary model
buffers into Goblin2's larger model allocation and rewrites the packed skinning
indices for Goblin2's palette. Goblin2 is used instead of the normal Green
Goblin archive because it has enough in-place capacity for all five buffers.

The builder is hash-gated to the supplied retail Mysterio and Goblin2 files.
Its default action creates `built/goblin2.data` and `built/goblin2.dict`
without touching the game. Use `--install` to preserve both retail Goblin2
files under `originals` and install the prototype, or `--restore` to restore
those verified backups.

Structural validation passed:

- 2,561 vertices were remapped.
- All 32 actively weighted local bones resolved.
- The seven Mysterio meshes decode successfully in Goblin2's larger model
  allocation.
- No bytes outside the seven intended model-buffer ranges changed.
- Built archive SHA-256:
  `15A5ED0011A1A83D3B58CD9652741EFFC44861C090CB6938BFA6F530E0046039`.

This first pass intentionally retains Goblin2's non-model resources and does
not yet transplant Mysterio textures. The runtime acceptance test is whether
the Goblin2 selectable slot can enter a level without the endless loading loop.

The first runtime build crashed at `Game.exe+0x5534`. The captured dump showed
a null material object while the loader was iterating the transplanted meshes.
Cause: Goblin2's 11-entry material relocation recipe was still being applied to
Mysterio's 9-entry material block. The corrected builder transplants that B008
recipe too, removes the two surplus dictionary instructions, re-indexes every
later dictionary reference, and limits all five model records to the source
sizes. The corrected dictionary decodes exactly seven meshes structurally.

That correction advanced the loader but exposed a second crash at
`Game.exe+0x397FB`. The dump showed the relocation loop beginning 24 bytes
before the real mesh-header array. The remaining cause was the two small B002
and B003 layout tables, which still described Goblin2's original nine-header
grouping. The builder now transplants those 76 bytes as part of the model too.

That build entered a level successfully, proving that the playable carrier and
all archive relocation stages work. The rendered model was severely exploded,
which isolated the remaining fault to skinning. The B008 recipe describes a
complete segment-3 companion payload: Mysterio's is `0x11B4` bytes, while
Goblin2's is only `0xF44`. The builder now expands the final archive segment,
copies Mysterio's complete companion payload, preserves Mysterio's original
vertex bone indices, and replaces six unavailable `spine3` hash references
with `spine2` while keeping all palette positions stable.

The next runtime test rendered a correctly shaped and animated body, but with
fallback black-and-white materials and no glass dome. The six primary Mysterio
textures require `0x36FE0` bytes and cannot fit losslessly in Goblin2's
original primary texture allocation. The builder now appends that complete
bundle to segment 0 and redirects the primary B601/B603 texture records to it.
All six DDS resources are found and named in the rebuilt archive, including the
512x512 body and 256x256 arm maps. The bubble is a separate 239-vertex model
group using the `mysteriohelmet` transparent material and still requires an
always-present head attachment.

The colored-body runtime test passed. An experimental build replaced the
missing cape-chain hashes with `spine2` and the clavicles. It loaded, but the
many-to-one remap collapsed the cape into large rigid strips across the body.
That substitution is disabled in the current build, restoring the visually
correct body and the original cape behavior until its weights can be properly
retargeted.

An experimental build merged the standalone 239-vertex dome into the primary
model as mesh 8 and registered the separate 64x64 `myst_helmet` texture bundle.
It crashed while loading a stage at `Game.exe+0x6E89`: the renderer rejected
the dome's native unskinned vertex/material layout inside the skinned primary
group. That merge is disabled in the current build. The helmet needs either a
real secondary head attachment or conversion to a compatible rigid-skinned
mesh before it can be enabled safely.

## Prototype 3S: Mysterio boss shot on Goblin2 controls

The stable colored-body build now has an optional, selective attack transplant:

```powershell
python build_prototype3.py --mysterio-shot --install
```

This keeps Goblin2's playable Razor Bat input, aiming, targeting, damage, and
projectile behavior. It replaces only the Razor Bat model/texture resource
slots with Mysterio's original `mysterioshot/shot` boss projectile and changes
the Goblin2 Razor Bat geometry reference in `ini/CustomEffects/Characters.ini`.
Goblin2's existing trail remains in place. The rebuilt archive round-trips
through the parser, and the transplanted shot exports as a valid 55-vertex,
80-face mesh. Runtime appearance and combat acceptance must still be checked
in the game.

Current installed Prototype 3S hashes:

- `goblin2.data`: `5E7430BF69652DD03291185D6D3603BC1FC90F065D8F0E456B3527A7BCB92996`
- `goblin2.dict`: `6D4739839A73071FCF68674F7FA2660AA9511337A7DD659F43295DCE3BD17B42`
- modified `CustomEffects/Characters.ini`: `EE5F04EEB562CC8828BA2AFE84DE09D99E1C4FEDCAE6A087927F2E3973F87CB6`

The first live test confirmed that the game boots, all Goblin2 moves work, and
the transplanted projectile does not crash. It also revealed that the shot was
effectively transparent. Mysterio's native `[Mysterio/Shot]` configuration and
the comparable Scorpion/Doc Ock boss shots all enable additive rendering, but
the initial Goblin2 Razor Bat override did not. The corrected override adds
`ScaleToGameplay = true` and `IsAdditive = 1`; it deliberately keeps Goblin2's
existing trail and does not import Mysterio's extra muzzle/trail effects.

The same live test reported substantially longer loading screens. The original
safe builder appended Mysterio's complete 225,248-byte texture bundle while
retaining Goblin2's now-unused 220,800-byte body-texture allocation, producing a
1,606,036-byte archive. The compact builder replaces that allocation in place
and shifts later segment-0 resources by only 4,448 bytes. The installed archive
is now 1,385,236 bytes—only 5,072 bytes larger than retail, including the larger
Mysterio model companion payload. All four model groups, 15 retained textures,
and both the Mysterio body and boss-shot meshes pass structural extraction.

The previously gameplay-confirmed enlarged build is preserved under
`baselines/working-expanded-shot-v1` for immediate rollback if the compact
layout exposes a runtime problem.

Use `python build_prototype3.py --restore` to restore the verified retail
Goblin2 archives and the original Razor Bat presentation. The previously
runtime-accepted colored-body files and pre-shot INI are also preserved under
`baselines/colored-body-v1`.

## Cape/bone-cap conclusion

The 72-bone hybrid rig does overrun a fixed stack array at
`Game.exe+0x3EE98`, but native Mysterio has 68 bones and stays below that
boundary. A 68-bone test gets farther and fails because Goblin2 animations use
numeric bone indices in a different order. The archive also contains several
57-entry per-bone arrays (`0x0170`/`0x0171`) that become 69-entry arrays in the
Mysterio boss archive, plus different hierarchy and bind payloads. Therefore an
exact animated cape is not unlocked by increasing one executable constant; it
requires a coordinated 68-bone animation/bind-table conversion. That larger
and riskier branch is intentionally deferred.
