# Friend or Foe general debug menu

This is the umbrella subsystem for general game debugging and experimental
developer features. Mysterio-specific builders, research, and continuation
notes live under `mysterio/`; the shared runtime implementation remains here
because Mysterio Lab and Mysterio Kit use the same actor, input, rendering,
CustomEffects, and Event Probe infrastructure as the rest of the debug menu.

This is a native 32-bit Direct3D 9 overlay loaded automatically by the game's
project-local `d3d9.dll` proxy. Its interface uses vendored Dear ImGui v1.92.9b
(MIT) with the official Win32 and DirectX 9 backends. Launch
`Game.FoFDev.SkipStartup.v10.exe` directly; no bridge or command window is
required.

## Current controls

- Controllers use SDL2 GameController mappings when `SDL2.dll` is available,
  then fall back to XInput (Xbox, Steam Input, or DS4Windows), direct
  PS5/DualSense HID input (USB or Bluetooth), and generic Windows joystick input.
  `Options`/`Start` opens or closes FoFDev. D-pad Up/Down selects, D-pad
  Left/Right changes a value, `Cross`/`A` activates, `Square`/`X` restores the
  value captured at startup, `L1`/`LB` and `R1`/`RB` change pages, and
  `Circle`/`B` closes the menu.
- `F1` opens or closes the overlay. The mouse cursor is drawn only while the
  overlay is open, and mouse-selected tabs remain selected until changed.
- The Tools page has a persistent `Pause game when debug menu is open` option.
  It defaults off. When enabled, FoFDev uses the retail pause and resume
  lifecycle, resumes only pauses it owns, and leaves a pre-existing game pause
  alone. Keyboard and mouse messages are consumed while the menu is open.
- While the overlay is open, keyboard arrows select/change values, Enter or
  Space activates, `R` or Backspace restores a table value, Tab/Page Down goes
  to the next page, Page Up goes to the previous page, and Escape closes it.
- `F2` toggles player-side invincibility.
- `F3` toggles one-hit kill for hostile entities.
- `F4` snapshots the expanded ten-slot native actor pool and sends
  every validated living hostile through the native damage/death path.
- `F5` calls the captured native in-engine-sequence exit wrapper only while the
  gameplay state is in the observed cutscene mode 6. Runtime acceptance of the
  new path is still pending.
- The Tools page can automatically invoke that same native exit whenever mode 6
  begins, load the next location, or jump to the world's next boss fight. The
  two progression actions are enabled only when the current world supplies the
  requested target. `NO DESTINATION` means that link genuinely does not exist
  in the current world (the hub can have a boss link but no ordinary next-level
  link). If opening FoFDev also opens the retail pause menu, the action returns
  to gameplay through the game's native mode setter before starting the load.
  All three level-load actions close FoFDev and release any menu-owned native
  pause before beginning streaming.
- `F6`/`F7`/`F8`/`F9` mark baseline, event start, event active, and event end for
  the Event Probe. `F10` toggles configured writer tracing, `F11` reloads its
  INI, and `F12` performs a manual export. See `EVENT_PROBE.md`.
- The `MYSTERIO LAB` page guides one boss move at a time. It records the user's
  visual description into the same probe session. Its normal workflow needs
  only one reaction: press F12 when the move is recognized to save the previous
  eight seconds, then identify and describe it in the menu.
- The lab additionally reads the same character animation record used by the
  retail `ANIMATION NAMES BELOW CHARACTER` display. It logs hostile animation
  transitions and automatically exports known Mysterio attack animations;
  manual F12 capture is now a fallback rather than a timing requirement.

## Actor and camera pages

The Actors page inspects the native actor pool and validates the known character
vtable, role, health, and maximum health. On the verified V10 executable,
FoFDev expands the pool from eight to ten total objects, leaving eight reusable
slots after the player and ally. Its controlled spawner accepts only resources
already loaded by the game's own character registry, tracks its creations, and
routes cleanup through native damage/death handling. It is not a global actor
or resource browser.

The Camera page follows the V10 camera manager at `0x006A9930`, its gameplay
controller at `+0x08`, and the controller's camera at `+0x98`. Ghidra confirms
that `0x0040E63E` updates eye `+0x60`, target `+0x6C`, and the right-handed view
matrix `+0x10`. The optional over-the-shoulder hook replaces only that frame's
view matrix; it does not write the engine camera coordinates, so offsets cannot
accumulate. Side, height, and distance are persistent and the feature defaults
off. Static evidence is complete, but visible gameplay acceptance remains
pending.

## Leftover debug-feature pages

The Visuals, AI/Nav, Combat, Sidekick, and Boss/World pages expose exactly 100
curated runtime values recovered from the retail executable's own debug/tuning
registry and the
[Spider-Man Friend or Foe Debug Table](https://github.com/Archiver-of-Triviality/Spider-Man-Friend-or-Foe-Debug-Table).
They are available only on the supported executable hash. Boolean entries
toggle; numeric entries use Left/Right or the keyboard arrows.

Static registry enumeration found 748 string-backed records, which explains the
repository author's conservative “more than 100” description. That larger set
also contains ordinary tuning values and overlapping metadata, so it is not a
list of 748 proven user-facing cheats. FoFDev limits the UI to 100 records with
valid live storage. The table's duplicate `Debug draw radius` row is shown once,
and its original `Double` starts at `0x0058EC54` and `0x0058EE10` are retained.
The reliable native F2/F3 combat hooks stay separate from older registry flags.

The earlier `Death Blow`, `Invincible Good Guys`, and `Infinite health for good
guys` registry-byte toggles were withdrawn after gameplay testing showed no
active retail effect. The replacement options hook the runtime damage path and
are enabled only for the supported executable hash below.

`Frame by Frame`, `Skip Boss`, and `Beat Boss Fast` were also removed from the
curated pages after testing. Decompilation showed that `Skip Boss` is only read
inside one boss state-machine wait; toggling it is not a “skip this boss now”
command. The first Tools-page implementation called the event-only helper at
`0x004DA986`; live testing proved that it changed the destination pointer but
did not start a complete transition. The replacement invokes the native
destination selector at `0x004DA986` and verifies that the chosen pointer was
written to the world manager, then invokes the gameplay transition routine at
`0x004E2C13`, supplying the gameplay state in EAX and the next-location or boss
selector on the stack exactly like the retail script interpreter. Calling only
the second routine entered loading mode without queuing a destination and could
hang after restarting a mission. Worlds whose ordinary active slot is empty use
the same transition override used by the retail frontend scripts. Live
 save/level-load acceptance is still required.

The final Nepal boss link normally selects `Nepal/4_Level/1_Area`, two areas
before Mysterio. For that exact destination only, the debug-menu boss action
replaces the selected record with `Nepal/4_Level/3_Area` (`0x005846F8`), the
actual Mysterio encounter. Every other world keeps its native boss link. This
guarded override is structurally verified and still requires an in-game test.

The direct Playground action is disabled. Runtime acceptance found that sending
the developer-arena destination through the campaign progression transition
reaches the world loader without a required character resource manager and
crashes at `0x004D6BD1`. Playground must instead use the complete debug-start
lifecycle, including player and sidekick setup, before it can be exposed again.

The experimental `Game.FoFDev.OriginalDebugStart.exe` route is also disabled.
It successfully reproduced screen 63, destination index 98, sidekick/suit
selection, and start mode 2, but the subsequent loader dereferenced a missing
current-location object at `0x004D97F5`. The experiments are preserved under
`debug-menu/research/spawn-research`; they are not part of the active runtime.

## Combat-trace status

The trace is hash-gated to `Game.FoFDev.SkipStartup.v10.exe` SHA-256
`4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6`.
REA/Ghidra and live Frida observations currently establish that:

- `CharacterDamageTaken` is registration/dispatch metadata, not the health
  mutation routine.
- The tempting subtract-and-clamp routine at `0x004111BF` did not execute in
  the controlled combat windows and is rejected as the live damage path.
- The live decrease at `0x00415AA6` is the debug cursor Y coordinate, as
  confirmed by decompilation, and is rejected.
- `GoodGuysHealthMultiplier` and `BadGuysHealthMultiplier` are float tuning
  descriptors whose defaults are stored at `0x0058ECC0` and `0x0058ECD4`.
  They are not damage functions; the former byte-oriented addresses used by
  the withdrawn scripts were unrelated.
- A pause-bracketed enemy trace visibly reduced the boss bar and produced
  apparent `100 -> 25` / `100 -> 4` memory copies. REA page-access monitoring
  observed those candidates from graphics-side code, so they are rejected as
  rendered copies rather than authoritative character health.
- Native runtime breakpoints resolved the shared `vtable + 0x220` health getter
  to `0x004511A2`. Current and maximum health are stored at entity offsets
  `+0x398` and `+0x39C`.
- Separate controlled hits converged on damage function `0x0045875F` and its
  authoritative health subtraction at `0x00458A7B..0x00458A8A`. The enemy pass
  changed `23.75 -> -16.25`; the player-side pass changed `900 -> 850`.
- Character-class values were rejected as a faction discriminator after the
  first gameplay build targeted the wrong side. A controlled two-direction
  trace plus the first hooked gameplay regression established the actual
  boundary relationship: player hits carry a target with `entity + 0x304 == 0`
  and an attacker with `+0x304 != 0`; enemy hits carry the inverse pair. The
  trace's original side labels were reversed and the gameplay result corrected
  them. The hook therefore classifies the relationship
  between both pointers, not either entity alone. Null-attacker, equal-side,
  and observed self-damage events pass through unchanged. The unrelated nested
  `entity + 0x2A0 -> +0x4C` flag was identical on both sides and rejected.

The included `combat_trace`, `controlled_combat_trace`, and `combat_input`
programs remain diagnostic tools. The menu hook is installed and hash-gated.
On 2026-10-20, the final in-game regression passed: F2 prevented enemy damage
only while enabled, and F3 made player attacks kill enemies in one hit only
while enabled. Disabling each option restored normal damage behavior.

Priority 4 now uses the exact eight pointers at `*[0x006A9900] + 0x0C..0x28`,
the player pointer at `+0x12C`, the character vtable `0x00564528`, faction byte
`+0x304`, and health `+0x398`. Live inspection established that the roster held
the player, sidekick, and six current encounter enemies. The new implementation
is structurally validated and installed, but still requires the user's
multi-enemy encounter acceptance test.

Priority 5's original `0x004E2C13` guess was rejected. Two Event Probe captures
then found the natural paired lifecycle: `0x004E3B7A` enters mode 6 and
`0x004E3BB7` exits it. Writer tracing caught the exit wrapper changing state
`+0x2C` from 6 to 0, copying 6 into `+0x30`, and setting `+0x58` to 1 in one
frame. Static decompilation confirms that the wrapper also notifies both
player-side actors, restores presentation state, and runs native cleanup. F5
now invokes this parameterless wrapper only when mode 6 is active. It is
installed but not claimed as working until the next in-game skip test passes.

## Event Probe status

The standalone controlled self-test verified automatic detection of an
event-only value, a monotonically decreasing counter, a temporary pointer
switch, and the exact writer instruction with a frame-pointer call stack. It
also verified indexed binary preservation of the eight-second pre-event ring.
The installed game initialized the probe at 100 ms intervals and remained
alive and responsive during a ten-second smoke test. Marker capture in the real
game still needs a user-driven event.

## Mysterio custom-effect learner

The earlier active-action observer was rejected after the boss-fight acceptance
test produced no names. The replacement hooks the retail CustomEffects
dispatcher at `0x004B6233`, resolves each request through the game's table at
`0x00584BD0..0x00586474`, and retains only `CustomEffects/Mysterio/*` entries.
`Show real custom-effect names above effects` projects the effect owner's own
position pointer into screen space. A short top-left fallback is used only when
the effect implementation does not expose a readable position.

To teach an unnamed move, wait until it is visible, enter a friendly name and
description, and press `Teach / update current action`. FoFDev stores the current
animation plus the observed CustomEffects paths in `FoFDev-mysterio-actions.tsv`
beside the DLL. Future exact matches are recognized and captured automatically.
The file is deliberately plain text so learned entries remain inspectable and
reversible.

## Playable Mysterio kit

The `MYSTERIO KIT` page is a staged player implementation built on Goblin2's
proven player controller. It does not import Mysterio's boss AI, arena phase
logic, or machine-owned attacks. The currently implemented pieces are:

- Homing energy orb: Goblin2's Razor Bat input, targeting, projectile and
  damage behavior use Mysterio's original boss-shot mesh from the installed
  compact Prototype 3S archive.
- Teleport dodge MVP: after explicitly enabling the kit, F10 while the menu is
  closed moves the player four world units along the current facing direction.
  It calls character vtable `+0x5CC`; Ghidra resolves that wrapper through
  `0x00459EB5`, which updates the character position and synchronizes the
  collision proxy. A 700 ms cooldown prevents accidental repeated calls.

The kit starts disabled every launch. The appear/disappear visuals are not yet
attached to the dodge because their CustomEffects owner contract is still
unproven. Laser blast, laser sweep, seven-hit shockwave, Spike Beam and pillar
storm remain visibly marked `TRACE REQUIRED` or `PLANNED` in the menu; no
unsafe boss-only dispatcher calls are exposed as playable buttons.

The installed pre-kit rollback is
`backups\pre-mysterio-kit-v1-2026-11-12\d3d9.dll` (SHA-256
`2FA6DDC6461CBD33D2361D9040FEDBB6B82C060FF3DDA13F153A36434B8CF72D`).
The first kit build is SHA-256
`84E37A74C7FD3FFC9391CB019CD3DB0D5653750AD4149086E67AD636A15BC62F`.
Build and self-test passed; direction, collision, distance, and current compact
orb appearance still require visible in-game acceptance.

## Build

Run `build.ps1`. It uses the portable project-local x86 w64devkit compiler,
vendored MinHook 1.3.4, and vendored Dear ImGui 1.92.9b sources. It also runs
the Event Probe self-test and fails the build if that test fails. The resulting file is
`build\d3d9.dll`; the same build also produces
`build\event_probe_selftest.exe`. Copying the DLL and
`FoFDev-event-probe.ini` beside the game enables the overlay and probe. Removing
the DLL disables both.

The proxy forwards the game's imported `Direct3DCreate9` call to the Windows
system DLL, then chains the real device `EndScene` function and preserves
ImGui device objects across reset. This avoids
overwriting the original executable and remains compatible with the observed
NVIDIA/RTSS hook layer.
