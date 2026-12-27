# Friend or Foe reverse-engineering notes

Last updated: 2026-10-02

## Evidence policy

These notes distinguish static evidence, structural validation, and runtime
acceptance. Function names are descriptive labels only when the evidence is
strong enough. The retail executable and preserved asset backups must remain
unchanged; experiments should be hash-gated and reversible.

## Project inventory

The workspace currently contains 2,820 files totalling approximately 5.08 GB.
The largest relevant groups are 533 `.data` archives, 528 `.dict` programs,
145 XACT `.xwb` banks, 241 extracted DDS files, and 14 Bink movies.

Important existing work:

- `fof-research-toolkit/`: read-only Python archive analysis, texture and OBJ
  extraction, rig comparison, and five passing self-tests.
- `debug-menu/mysterio/`: six generations of asset experiments, guarded
  builders, preserved retail archives, exports, and crash-analysis notes.
- `debug-menu/research-tools/`: hash-gated, read-only process inspection and focused
  Mysterio dump analysis.
- `Spider-Man_Friend_or_Foe_Modding_Project.md`: earlier file-format research.
- `Game Files/Spider-Man - Friend or Foe/`: the installed game and loose assets.

No Ghidra project, IDA database, Cheat Engine table, x32dbg project, native
FoFDev source tree, ASI loader, or proxy `d3d9.dll`/`dinput8.dll` was found.

## Executables and loading model

`Game.exe` contains the gameplay, rendering, Bink, character, boss, and tuning
strings. The two approximately 710 KB executables are launchers: their imports
include `CreateProcessW`, while they do not import Direct3D or Bink.

Supported gameplay build:

- File: `Game Files/Spider-Man - Friend or Foe/Game.exe`
- Size: 2,320,896 bytes
- SHA-256: `E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A`
- PE machine: `0x14C` (32-bit x86)
- Preferred image base: `0x00400000`
- Entry RVA: `0x0012FD2C`
- Image size: `0x0034F156`
- ASLR: absent (`DYNAMIC_BASE` is clear)
- Relocation directory: absent
- DEP opt-in: absent

Because this build has neither ASLR nor relocations, observed absolute addresses
are stable under normal loading. FoFDev should still record RVAs and use guarded
signatures so unknown builds fail safely.

Major imports include Direct3D 9, D3DX9_33, Bink, X3DAudio 1.1, WinMM, COM,
registry APIs, and synchronous/overlapped Win32 file APIs. `Game.exe` imports
`BinkOpen`, frame/decode functions, sound setup, skip/wait, and close directly
from the bundled `binkw32.dll`.

## Current installation is not a retail asset baseline

`Game.exe` itself matches the supported retail hash, and `mysterio.data` matches
its preserved original. However, the active Goblin2 pair is Prototype 3:

- Active `goblin2.data`: `15A5ED0011A1A83D3B58CD9652741EFFC44861C090CB6938BFA6F530E0046039`
- Preserved original: `68C52360ACFE195284B7DC0DEBEC12AEA1F389EBFE4BD9AC79727AE6387EB898`
- Active `goblin2.dict`: `D3FF8B5C752F5C34A587D0EB2B543462617FE70448F19F3D39841F6ABC904208`
- Preserved original: `8993B9AB76298ED3D14C27C9C8D0C49A069D7781F44CEE8E2C2F8224D9C17323`

The 2026-10-02 runtime check visibly loaded the playable Mysterio body in the
Goblin2 sidekick slot. Retail-vs-mod conclusions must account for this until a
controlled test temporarily restores the verified original pair.

## Character and Mysterio resources

Playable archives include Spider-Man, Black Suit, Black Cat, Blade, Doctor
Octopus, Goblin2, Green Goblin, Iron Fist, Lizard, Prowler, Rhino, Sandman,
Scorpion, Silver Sable, and Venom. Boss-specific variants exist for Doctor
Octopus, Green Goblin, Rhino, Sandman, Scorpion, and Venom.

Mysterio has:

- `art/characters/mysterio.data` and `.dict`
- `art/characters/mysterionis.data` and `.dict`
- five stage-swap NIS pairs plus meeting and defeat NIS pairs
- boss dialogue/SFX banks and generic Mysterio dialogue/SFX banks
- numerous named effects embedded in `Game.exe`

Existing work proves that a playable carrier can render and animate the main
Mysterio body. It does not yet instantiate the native 68-bone boss rig or the
standalone helmet group. This is later-phase evidence and is not a reason to
skip the debug/trainer infrastructure.

## Priority 1: startup movies

The executable contains a distinct contiguous startup list:

- `art/fe/movies/publish.bik`
- `art/fe/movies/nlg.bik`
- `art/fe/movies/beenox.bik`
- `art/fe/movies/marvel.bik`
- `art/fe/movies/columbia.bik`

Story/reward movies are referenced separately, including `intro.bik`,
`mb_plot.bik`, `mb_loc1..5.bik`, `credits.bik`, and trailers.

`ini/fe.ini` already contains:

```ini
skip_start = 1
```

Controlled runtime testing on 2026-10-02 disproved this candidate. With no
keyboard/controller input, the supported `Game.exe` displayed the Columbia
legal/startup screen and continued into the logo sequence. The earlier apparent
pass was caused by manual user input and must not be treated as acceptance.

Renaming only the five startup Bink files was also rejected. The legal screen
still appeared, after which the game stalled on a black/loading screen. All five
files were restored with their original hashes. The legal screen is therefore
at least partly engine/front-end driven, and the startup state machine expects
the queued Bink resources to exist.

A separate hash-gated experiment (`Game.FoFDev.SkipStartup.exe`) NOPs the five
adjacent calls that populate the startup Bink queue. It exited before a stable
window could be captured, so an empty queue violates another startup invariant.
This is documented as a failed research build, not a usable patch.

Two conditional code-cave builds preserve the queue and recognize only the
five exact startup path pointers. Version 3 targets the same finalize branch
used by a real Skip input, allowing non-startup movies to fall through to the
original code. A clean run proved that v3 reaches the main menu, but user
observation showed that it remains incomplete: the engine-driven intro splash
and final startup presentation were still visible.

Static follow-up identified two separate FEN splash classes:

- `art/fe/splashcolumbia.fen`, whose update routine advances a timer and calls
  the common screen completion method after a threshold or accepted input.
- `art/fe/splashSpideyMerchandise.fen`, whose update routine invokes a distinct
  completion helper that also preserves its setup/cleanup side effects.

Version 4 retained v3's exact-path Bink handling and redirected only those two
splash update methods through their native completion functions. It was
rejected after direct user observation: the legal screen remained visible and
the merchandise screen merely ended faster. The first stable automated capture
had missed those transient frames.

Factory-table analysis maps the Columbia and merchandise cases to screen IDs
60 and 61. Version 5 hooks the script interpreter immediately before its screen
construction call and suppresses only those two IDs. Therefore neither splash
object reaches initialization, activation, or rendering; all other front-end
screen IDs still use the retail construction routine. Its branch targets and
retail fall-through path passed static verification, and a clean launch stayed
responsive.

Further analysis mapped the first legal screen to `art/fe/legal.fen` (factory
ID 57) and its update routine to VA `0x0049EB7B`. Directly suppressing that
screen or forcing completion before its normal guard caused runtime failure.
Version 8 instead preserves legal-screen construction and the retail readiness
check, but makes its timer comparison take the native expired route. It keeps
the v5 filters for IDs 60 and 61 and the exact five-path Bink handling.

The user tested the candidates in-game and selected
`Game.FoFDev.SkipStartup.v8.exe` as the best clean intro-skip build. Priority 1
is accepted for the supported retail hash. Later experimental builds are not
recommended.

## Damage-system lead

The executable includes a developer tuning/debug group with the adjacent labels
`Death Blow`, `Invincible Good Guys`, and `Infinite health for good guys`.
Three small registration routines reference these labels. This is a stronger
first lead than freezing a discovered HP address, but it is not yet proof of
the damage-processing function or runtime semantics.

Next controlled work:

1. Identify the objects returned by the tuning-variable registration calls.
2. Observe their values in a clean process and toggle one value at a time.
3. Test player damage, partner damage, enemy damage, hazards, falls, and bosses.
4. Trace reads of the resolved values into the actual damage/death pathway.
5. Only then name and hook the target-classification/damage functions.

## Runtime caution

Prior dumps show an early `msvcr80.dll` crash when RTSS injects
`RTSSHooks.dll`. Close RTSS temporarily during debugging and warn when overlay
modules are present. This is an environment conflict, not evidence about game
logic.

## 2026-10-20 Event Probe and Priority 4/5 correction

User gameplay rejected both initial Priority 4 and Priority 5 implementations.
The passive health-getter sweep did not reach the encounter enemies, and the
guessed reason-3 sequence exit reached a guarded routine whose required context
was absent. Both failures are preserved as negative evidence.

Live manager inspection then identified the exact eight-slot current encounter
roster at manager offsets `+0x0C..+0x28`; it contained two player-side actors
and six hostile actors in the controlled scene. F4 now snapshots that roster,
validates the character vtable/faction/health fields, and invokes the verified
native damage path for each living hostile. This candidate is installed but
not yet user-accepted in a multi-enemy encounter.

Before more manual Priority 5 reversing, FoFDev gained a generic Event Probe.
It samples stable globals plus manager/world/gameplay/entity objects every
100 ms, preserves eight seconds of binary prehistory, records F6-F9 event
phases, classifies marker diffs, monitors configured candidates, and can trace
the exact instruction and frame-pointer call stack writing a configured range.
Outputs are staged as research Markdown and known-address candidate CSV files;
promotion into the canonical address table remains an explicit reviewed step.

The second cutscene capture enabled writer tracing for the synchronized state
fields. A single frame recorded `0x004E2168`, `0x004E2179`, and `0x004E319C`
with their call stacks through `0x004E3BC4/0x004E3BD4`. Static decompilation
identified the containing parameterless wrapper at `0x004E3BB7` as the natural
counterpart to the mode-6 entry wrapper at `0x004E3B7A`. It restores mode 0,
notifies both player-side actors, re-enables presentation state, and performs
the associated cleanup. F5 now calls this wrapper only while mode 6 is active.

Runtime acceptance was interrupted by an environment-level startup failure:
the patched executable, preserved pre-F5 DLL, original accepted F1-F3 DLL,
no-proxy configuration, and untouched retail `Game.exe` all crashed at the
same `MSVCR80.dll + 0x1500A` address. This rules out the F5 change as the cause.
A clean Windows restart is required before continuing the gameplay test.
