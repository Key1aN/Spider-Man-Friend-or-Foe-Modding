# Mysterio archive analysis

## Bottom line

The retail `mysterio.data/.dict` pair is a complete, unusually effect-heavy boss package, not a hidden or nearly finished playable-character package. It contains a humanoid rig, boss locomotion/hover states, reactions, collision/physics metadata, nine model/effect groups, and a substantial scripted boss attack graph. It does not contain the clustered player-controller resources that appear together in Spider-Man, Goblin2, and Venom.

The most viable playable-Mysterio path remains a playable carrier (Goblin2 is the closest tested rig) with Mysterio presentation and selected boss attacks transplanted one at a time. Redirecting the whole Mysterio archive would discard the controller, traversal, targeting, input, combo, co-op, and UI graph that a selectable character requires.

## Extraction scope and integrity

The PC format is not a conventional archive with a stored member-file table. The `.dict` is a 5,032-instruction construction/relocation program over eight declared `.data` segments. Mysterio declares 42 root resources, but the current format evidence does not establish 42 independent byte ranges or filenames.

The extraction therefore preserves and inventories all provable content:

- all non-empty physical segments, byte-for-byte;
- every dictionary instruction and resource-family count;
- all hash-resolved resource occurrences and printable strings;
- all 37 DDS textures, losslessly;
- all nine model groups as OBJ plus per-group manifests;
- the complete detected skeleton name table and secondary bone sequences;
- equivalent inventories for Spider-Man, Goblin2, Venom, and six retail boss archives.

Local outputs belong under `debug-menu/mysterio/research/archive-analysis-2026-10-31/extracted` and are intentionally gitignored. The build is reproducible through `build_inventory.py`. The original pair was not modified and still hashes to:

- `mysterio.data`: `9901F47C6BA06E6B417B18F5A97340E946E1099622EF1BAC06D93A308451D756`
- `mysterio.dict`: `FD30352CB188E6EA7F216374E89E1072DC4159DA250D273FAC9835038EA762A1`

## Structural comparison

| Archive | Role | Roots | Instructions | Resolved names | Primary bones | Linked `*gameplay` animation bundle |
|---|---|---:|---:|---:|---:|---|
| Mysterio | boss | 42 | 5,032 | 326 | 68 | absent |
| Spider-Man | player | 94 | 23,830 | 1,306 | 85 | `spidermangameplay.data/.dict` |
| Goblin2 | player | 69 | 12,273 | 660 | 57 | `goblin2gameplay.data/.dict` |
| Venom | player | 79 | 17,982 | 798 | 77 | `venomgameplay.data/.dict` |
| Doc Ock boss | boss | 41 | 6,956 | 323 | 140 | no player bundle for this boss archive |
| Scorpion boss | boss | 42 | 5,889 | 367 | 73 | no player bundle for this boss archive |

Mysterio's size and graph density are in the boss range. The clearest format-level difference is the animation/state family `0x0171`: Mysterio has 1,710 instructions, versus Goblin2 6,423, Venom 10,618, and Spider-Man 12,095. The broader `0x01E0` family is similarly small: 745 for Mysterio versus 4,230–7,920 for the players.

## Evidence ledger

| Exact source | Resource/state | Interpretation | Classification | Confidence |
|---|---|---|---|---|
| `characters/mysterio.data` at `0xCF170`, `0xD1E08`, `0xD6228`, `0x100354`–`0x1019F8` | `attack_bomb_throw`, `attack_laser_sweep`, `attack_summon_column`, `attack_bombs`, `attack_spike_beams`, `attack_energy_orb`, `attack_laser_blast`, `attack_energy_scatter`, `attack_pillar_storm` | A real multi-phase attack repertoire exists and could supply playable specials after controller integration. Its names and surrounding phase states are boss scripting, not a player combo tree. | Boss-only; reusable move content | High |
| `characters/mysterio.data` at hash occurrence `0x10199C` | `AIProjectile_MysterioBoss_EnergyOrb_Ground` | The projectile class explicitly identifies the owner/use case as the Mysterio boss. | Boss-only | High |
| `characters/mysterio.data` at `0x1028AC` and hash occurrences around `0x102694`–`0x1029A0` | `boss_done`, `react_defeat`, `FlagMysterioDefeatReactionDone` | Boss-completion and boss-defeat handoff states are present. | Boss-only | High |
| `characters/mysterio.data` at `0x1012EC` | `spawn_minions` | Summoning is part of the encounter graph. It is not evidence of a partner/assist controller. | Boss-only | High |
| `characters/mysterio.data` at `0xFFDA8`, `0xFFEF0`, `0xFFFEC`, plus hash occurrences throughout `0xFFD40`–`0x102950` | `idle`, `fall_idle`, `fall`, `move_idle_base`, `move_idle_hover`, `MovementState`, `ZMovementState`, `IsAerial`, `LedgeControl` | Mysterio has generic animation-state machinery and limited fall/hover behavior. These fields also occur in bosses and do not form a player traversal graph. | Shared engine/boss movement | High |
| Mysterio resolved-name inventory | No `run`, `walk`, `jump_up`, `jump_land`, `double_jump`, `dodge_up_windup`, `move_run`, `move_jump`, `move_idle_combat`, `JumpPhysics` | The standard player locomotion cluster is absent. All three compared playable archives contain it. | Missing player-only graph | High |
| Mysterio resolved-name inventory | No `AnimController`, `WiiAttack`, `WiiJump`, `WiiSpecial`, `AddComboGrabBonus` | No player animation controller, legacy input actions, or combo bookkeeping was found. All three compared players contain these markers. | Missing player-only graph | High |
| Mysterio resolved-name inventory | No `Camera`, `SyncTarget`, `UnsyncFromTarget`, `ShowIconOverOpponent`, `HideIconOverOpponent`, `CollisionSize`, `DamageProperties`, `DeathFrame` | Player camera/target/HUD actions and the normal damage/death property cluster are absent. | Missing player-only graph | High |
| `characters/mysterio.data` at `0xFFA44`, `0xFFA8C`, `0xFFD98`, `0xFFDA4` | `DisableUserControl`, `EnableUserControl` | These are real control-gating actions, but they surround scripted appear/disappear/sequence behavior and also occur in normal player archives. They do not implement input mapping. | Shared cinematic action | High |
| `extracted/mysterio/skeleton.json`, primary table at original `mysterio.data+0xFD04C` | 68-bone rig; 53 standard humanoid bones shared with Goblin2; 15 Mysterio-only bones are `spine3` plus cape chains | Strong compatibility evidence for a presentation transplant, but the cape bones make direct use with Goblin2's 57-index animation graph unsafe. | Shared humanoid rig plus boss cape | High |
| `characters/mysterio.data` around `0x106240`–`0x1066A0` | `physbone_head`, torso, arms, hands, thighs, calves | Standard articulated collision/physics proxies exist. No Mysterio-specific player ragdoll/controller marker was found. | Shared physics | Medium-high |
| `extracted/mysterio/models/group_0.obj.json` through `group_8.obj.json` | Body/arms/head; impulse; two rings; invisibility meshes; shot; effect geometry; brick wall/floor | The nine groups cover body presentation and encounter attacks/arena props. There is no player weapon inventory or player socket graph. Helmet references (`mysterio/myst_helmet`, `helmet/helmet`) are useful for a rigid head attachment. | Mostly boss presentation/effects | High |
| `Game.exe` file offsets `0x1787A4`–`0x178944` | repeated `AI/Bosses/Mysterio` | The retail executable registers Mysterio through the boss AI namespace. | Boss-only actor class | High |
| `art/animation/linked/` | `spidermangameplay`, `goblin2gameplay`, `venomgameplay` exist; no `mysteriogameplay`, `mysteriovsmedium`, or `mysteriovslarge` | The external linked animation sets expected for playable combat are absent. | Missing player-only assets | High |
| `art/fe/rewardschar.fen+0xC204` and `fegroupmainui.dmn+0x1F64` | `fe/textures/sidekicks/side_mysterio` | Mysterio has a frontend image registered under the sidekick texture naming convention. Unlike every selectable partner tested, the hash is absent from `sidekickselect.fen`, `hub.fen`, `traincharselect.fen`, `upgradechar*.fen`, and `vscharselect.fen`; it is used only by the rewards screen. | Cut/ambiguous naming; retail reward-only use | High |
| `art/audio/msxaudio/h_mysterio_eng_dlg.*` and `h_mysterio_sfx.*` | `h_` (hero) prefixed banks | Initially promising, but each bank contains only the template strings `Test` (and `DIA_Idle` for dialogue). After the name/header region, their payloads are byte-identical to the equally stubbed `h_spidermanblacksuit` banks. | Unused placeholder, not playable audio | High |
| `characters/mysterionis.data+0x9417C` | `holo_idle` (not `hollo_idle`) | The known hologram idle is **not present in `mysterio.data`**. It is in the separate NIS/cinematic archive. The same state appears in nearly every `*nis` archive and in multiple boss archives. | Shared NIS/boss hologram idle | High |
| `environments/nepal/4_level/3_area/gameworld.data` | `mysteriohologram1` through `mysteriohologram6` | These are boss-stage hologram scene objects, not player clones or assists. | Boss encounter | High |

## What the `holo_idle` clue actually means

The exact string is `holo_idle`. It is absent from the requested `mysterio.data/.dict` pair and present at `mysterionis.data+0x9417C`. It also appears in Black Cat NIS, Blade NIS, Goblin2 NIS, the other partner NIS archives, and the Doc Ock/Green Goblin/Rhino/Sandman/Scorpion/Venom boss archives. This makes it a shared NIS/boss presentation state, not a Mysterio-specific playable idle.

If a filename swap exposes `holo_idle`, the swap is selecting a presentation/NIS state that the carrier knows how to display. It does not establish that the Mysterio boss archive contains a dormant player controller.

## Most promising implementation route

1. Keep Goblin2's complete player graph: controller, input, camera, targeting, co-op AI, traversal, reactions, UI hooks, combos, and linked gameplay animations.
2. Keep the retail Mysterio pair untouched as the boss implementation.
3. Transplant only compatible Mysterio presentation resources into a copied Goblin2 slot. The safest visual target is the known 57-bone carrier, a rigid head-attached helmet, and cape weights retargeted to existing spine/shoulder/arm bones.
4. Add original boss attacks as discrete playable specials, one at a time, beginning with a self-contained projectile such as `attack_bomb_throw` or `attack_energy_orb`. Invoke each from an existing player special-action entry rather than importing the whole boss state graph.
5. Treat `holo_idle` as an optional retargeted cosmetic idle from `mysterionis`, not as the controller foundation.
6. Only pursue the native 68-bone rig after the four 57-entry `0x0171` animation-link arrays are extended/remapped and bind transforms are validated. That is the faithful cape path, but it is materially riskier than the carrier approach.

## Hidden-player-archetype assessment

There are two remnants that can look suggestive in isolation: the `side_mysterio` frontend resource name and the `h_mysterio_*` audio-bank names. Retail usage resolves both false positives: the image is rewards-only and absent from every selectable-character screen, while the audio banks are one-entry test templates. No Mysterio linked gameplay bundle, input actions, player controller, combo graph, co-op hooks, selectable UI wiring, or player camera/target graph was found.

Assessment: there may have been a naming placeholder or very early roster experiment, but the shipped PC data does not contain a partially wired Mysterio player archetype.
