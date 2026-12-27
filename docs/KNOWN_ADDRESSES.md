# Known addresses — supported retail `Game.exe`

Build SHA-256: `E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A`

Preferred base: `0x00400000`. The executable is x86 and has no relocation
directory or ASLR flag. RVAs remain the canonical notation.

| Assigned label | RVA | Example VA | Evidence | Confidence | Signature status |
|---|---:|---:|---|---|---|
| `RegisterDeathBlowTuningVar` | `0x0013458A` | `0x0053458A` | Routine loads the `Death Blow` label at `0x005641EC`, calls the common registration path, and stores its result | Medium | Not created |
| `RegisterInvincibleGoodGuysTuningVar` | `0x00134613` | `0x00534613` | Routine loads `Invincible Good Guys` at `0x005641F8`, calls the same registration path, and stores its result | Medium | Not created |
| `RegisterInfiniteGoodGuysHealthTuningVar` | `0x0013469C` | `0x0053469C` | Routine loads `Infinite health for good guys` at `0x00564210`, calls the same registration path, and stores its result | Medium | Not created |
| `RegisterNamedTuningVarCandidate` | `0x0000DF5E` | `0x0040DF5E` | Common callee used immediately after all three label loads | Low | Not created |

The three descriptive names identify registration behavior only. None is yet
an invulnerability, OHK, HP-write, or damage function. Calling conventions,
returned object layouts, and gameplay consumers remain unknown.

## Related static objects

| Purpose | Example VA | Notes |
|---|---:|---|
| Death Blow label | `0x005641EC` | ASCII string in the executable |
| Invincible Good Guys label | `0x005641F8` | ASCII string in the executable |
| Infinite health label | `0x00564210` | ASCII string in the executable |
| Death Blow name hash | `0x0058ED30` | Runtime hash in the tuning descriptor |
| Death Blow boolean | `0x0058ED34` | Registered tuning value; default 0 |
| Invincible name hash | `0x0058ED44` | Runtime value `0xD60CFBB3` for the verified label |
| Invincible Good Guys boolean | `0x0058ED48` | Registered tuning value; default 0; guarded FoFDev toggle implemented |
| Infinite-health name hash | `0x0058ED58` | Runtime hash in the tuning descriptor |
| Infinite-health boolean | `0x0058ED5C` | Registered tuning value; default 0 |

The descriptors are five fields wide: type pointer, label pointer, runtime name
hash, boolean value, and trailing storage. Consumers access them through the
registered tuning system, explaining the absence of direct code references to
the value bytes. `Invincible Good Guys` can now be changed reversibly through
the guarded live bridge, but its exact target coverage still requires gameplay
testing.

## Startup movie path

| Assigned label | RVA | Example VA | Evidence | Confidence |
|---|---:|---:|---|---|
| `QueueStartupLogoMovies` | `0x00098B72` | `0x00498B72` | Queues the five dedicated publisher/developer Bink paths, then requests the next front-end operation | High |
| `AppendStartupMoviePathCandidate` | `0x0009FE97` | `0x0049FE97` | Appends a path to the five-entry array at `0x006975EC` and increments the count at `0x0069EB00` when below five | High |
| `StartupMovieCompletionHandlerCandidate` | `0x0009FED0` | `0x0049FED0` | Handles input/transition logic, removes the first queued path, decrements the count, and requests the next item or cleanup | Medium |

Suppressing all five append calls produced an early process exit. These
addresses are research leads, not an accepted startup patch.

The current v3 experiment hooks RVA `0x0009FF18` and conditionally branches to
RVA `0x0009FFE2`, the normal Skip-input finalization path. Its guarded code cave
is at RVA `0x00155435`. Runtime acceptance remains pending due to an injected
overlay/CRT startup crash.

| Assigned label | RVA | Example VA | Evidence | Confidence |
|---|---:|---:|---|---|
| `UpdateColumbiaSplash` | `0x000A73FA` | `0x004A73FA` | Advances the `splashcolumbia.fen` timer, accepts Skip input after a threshold, and calls common screen completion | High |
| `UpdateMerchandiseSplash` | `0x000A74C9` | `0x004A74C9` | Advances the merchandise splash and calls its side-effect-preserving completion helper | High |
| `FinishMerchandiseSplash` | `0x000A752D` | `0x004A752D` | Runs one-time front-end setup and then common screen completion | High |
| `CreateFrontEndScreen` | `0x00098D7A` | `0x00498D7A` | Factory dispatches IDs 0–63 through a jump table | High |
| `CreateFrontEndScreenFromScript` | `0x000E5FFF` | `0x004E5FFF` | Constructs and activates the screen requested by the bytecode handler | High |
| `ScriptCreateScreenCall` | `0x000D912D` | `0x004D912D` | Call site receives the requested screen ID as its pushed argument | High |

V4 retains the v3 Bink hook and redirects the two update entries above through
their existing finish functions. Its SHA-256 is
`4831DE7D390287A96545137CB84338FE6B021CF907A96B1090F30E49BBE72ED4`.
User observation rejected it because both screens could still render before
their first update completed them.

V5 instead hooks `ScriptCreateScreenCall` and suppresses factory construction
only for screen IDs 60 (`splashcolumbia.fen`) and 61
(`splashSpideyMerchandise.fen`). Its screen-filter cave is VA `0x00555490`;
all other screen IDs call the retail factory wrapper unchanged. V5 SHA-256 is
`34ECEDF25E456FEA3D53CA8285A0F51C14A5809D20EBE730474412193FD4DD11`.

The first legal screen is factory ID 57 and loads `art/fe/legal.fen`. Its update
routine begins at VA `0x0049EB7B`; the timer-expired branch is at VA
`0x0049EB99`, and the retail readiness check begins at VA `0x0049EBC8`.
Accepted v8 changes only that conditional timer branch to its expired path,
retains the readiness check, and keeps v5's screen-ID and Bink filters. V8
SHA-256 is
`1A492E77238DD8B486C0E8BEFE91CBCFD2BD80E15C053772C4520D1C56FB9A3A`.

## Runtime character and encounter structures

| Assigned label | RVA | Example VA | Evidence | Confidence |
|---|---:|---:|---|---|
| `GameManagerPointer` | `0x002A9900` | `0x006A9900` | Live pointer snapshots plus manager initialization/control flow | High |
| `CharacterDamage` | `0x0005875F` | `0x0045875F` | Controlled enemy-hit and player-hit traces reached authoritative health subtraction | High |
| `CharacterVtable` | `0x00164528` | `0x00564528` | All eight live current-roster character objects shared this vtable | High |

For the supported build, `*GameManagerPointer + 0x0C..0x28` is an eight-pointer
current character roster. A controlled live snapshot contained the player,
sidekick, and six encounter enemies; manager initialization copies exactly
eight entries from this range. The player pointer is also stored at manager
offset `+0x12C`. Character faction is at `+0x304` (`0` hostile, nonzero
player-side in the controlled traces), current health is at `+0x398`, and
maximum health is at `+0x39C`.

## In-engine sequence lifecycle

| Assigned label | RVA | Example VA | Evidence | Confidence |
|---|---:|---:|---|---|
| `EnterInEngineSequenceMode6` | `0x000E3B7A` | `0x004E3B7A` | Marked capture plus decompilation: actor notification, mode 6, presentation disable | High |
| `ExitInEngineSequenceMode6` | `0x000E3BB7` | `0x004E3BB7` | Exact writer trace plus decompilation: mode 0, actor notification, presentation enable, cleanup | High |
| `SetGameplayMode` | `0x000E207A` | `0x004E207A` | Writes prior mode at state `+0x30` and new mode at `+0x2C` | High |

Writer tracing of a natural cutscene end recorded instructions `0x004E2168`,
`0x004E2179`, and `0x004E319C`, all called through the native exit wrapper.
The observed state transition was `+0x2C: 6 -> 0`, `+0x30: 0 -> 6`, and
`+0x58: 0 -> 1`. F5 is guarded on current mode 6 and calls the parameterless
exit wrapper; in-game skip acceptance remains pending.
