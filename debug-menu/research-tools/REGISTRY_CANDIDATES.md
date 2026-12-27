# Friend or Foe: remaining string-backed debug candidates

## Scope

The executable contains 748 string-backed registry records. Of those, 714 use the game's normal Boolean, integer, or floating-point debug-value handlers. The current FoFDev menu already covers 100 scalar records, leaving 614 scalar slots to investigate (including duplicate labels and aliases).

This report ranks records by static evidence in this exact executable. An address is considered stronger when game code directly reads it and the surrounding function makes the effect understandable. Static evidence does **not** replace an in-game acceptance test.

Important layout detail: the registry record address is metadata. For ordinary scalar records, the live value is at `metadata + 0x14`. The addresses below are the live value addresses.

## Best new candidates

| Priority | Live address | Type/default | Registry label | Static interpretation |
|---|---:|---|---|---|
| A | `0x0058F6B0` | int / `-1` | Spidey Health Upgrade Level | Runtime override read by the character-upgrade setup path. `-1` means use profile/save; test `0..3`. |
| A | `0x0058F6C4` | int / `-1` | Spidey Toughness Upgrade Level | Same active override path; test `0..3`. |
| A | `0x0058F6D8` | int / `-1` | Spidey Damage Upgrade Level | Same active override path; test `0..3`. |
| A | `0x0058F6EC` | int / `-1` | Sidekick Health Upgrade Level | Same active override path; test `0..3`. |
| A | `0x0058F700` | int / `-1` | Sidekick Toughness Upgrade Level | Same active override path; test `0..3`. |
| A | `0x0058F714` | int / `-1` | Sidekick Damage Upgrade Level | Same active override path; test `0..3`. |
| A | `0x0058F728` | int / `-1` | Sidekick Special Grab Upgraded | Active override; test `0` and `1`, restore to `-1`. |
| A | `0x005920E8` | bool / on | ProjectilesEnabled | Directly gates projectile creation. A useful reversible global gameplay test. |
| A | `0x00590524` | bool / off | Display state | Active AI diagnostic that prints each actor's current state. |
| A | `0x005906DC` | bool / off | Draw navmesh current poly only | Active navigation visualizer; code emits `drawing poly: %d`. |
| A | `0x005906F0` | bool / off | Clear debug polys | Active one-shot command which clears debug polygons and resets itself. |
| A | `0x00590894` | bool / off | Dump attack combos | Active one-shot dump command which resets itself; output is probably in the developer log/console. |
| B | `0x0058F304` | bool / off | AutoWebZip | Read by the large gameplay/script command interpreter. Active, but its exact trigger conditions need live testing. |
| B | `0x005905C4` | bool / off | Do tweaker mode | Switches an AI controller into a manual developer mode. Use only with the related `Block` control. |
| B | `0x00590650` | bool / off | Block | Active inside tweaker mode; drives a manual AI state rather than normal player blocking. |
| B | `0x0058F2C8` | float / `-5.0` | DeathPlane | Used by 20 functions. Changes the world death-plane height; useful but unsafe at large values. |
| B | `0x00590678` | float / `0.0` | Min distance from player to kill all minions | Part of the encounter stuck-minion auto-kill test. It is a threshold, not an immediate kill command. |
| B | `0x0059068C` | float / `1.0` | Min time to be stuck before autokill | Companion threshold for the same encounter recovery path. |
| B | `0x00591F58` | bool / off | Show Boss Locators | Active boss-location diagnostic. |
| B | `0x00592C6C` | bool / off | Draw venom bell states | Active boss-specific visualizer for Venom's bell logic. |
| B | `0x0058F534` | int / `10` | Vampire Mod Damage | Active damage tuning value with two direct reads. |
| B | `0x0058F548` | int / `10` | Vampire Mod Upgrade Damage | Active upgraded damage tuning value. |
| B | `0x0058F660` | bool / on | Show Combo Points | Active combo-points display gate. |
| B | `0x0058F64C` | float / `3.0` | Team Combo Bonus Time | Active timing value for the team-combo bonus. |

## Useful boss tuning clusters

The registry contains large groups of active, boss-specific values rather than one dependable universal boss-skip command. The most promising clusters control:

- projectile enablement, wave counts, projectile delays, and emerge/interruption times;
- debris-drop delays and durations;
- laser blast counts and rapid-shot timing;
- Venom bell-state rendering;
- water, pillar, and roaming damage.

Most of these values have one direct reader and only affect the matching boss phase. They should be exposed as named boss presets only after identifying the boss/function and testing the phase in game.

## Records to reject or defer

| Record | Reason |
|---|---|
| Sidekick Special Attack Upgraded (`0x0058F73C`) | No direct code reference was found, unlike the seven working upgrade overrides. |
| SkipBoss / BeatBossFast | They are not universal level-transition commands, and previous live tests already failed. `SkipBoss` participates only in limited boss wait/state logic. |
| Print debug text (`0x00590718`) | Misleading name: it removes pathfinding time-slice limits and can reach fatal assertions. Do not expose in the menu. |
| Fixed Sim FPS (`0x00591DF8`) | Read only when a separate global timing mode equals 2; changing it alone does nothing. |
| FreeTokens / ShowHealth / active-spawn name and geometry flags | No direct readers were found in this executable. They may be abandoned registry remnants. |
| WebZip speed/time/distance values | No direct readers were found; `AutoWebZip` is the only web-zip record with a direct read. |
| Camera/FOV/noclip/free-fly | No scalar records with these names exist in this 748-record registry. A camera feature will require tracing camera code rather than adding a registry toggle. |
| AI behavior strings such as `Move to next trigger volume` and `Kill everyone inside trigger volume` | These are string labels for behavior types/enums, not writable Boolean commands. They are valuable reverse-engineering clues but cannot be activated by flipping the string record. |

## Recommended live-test order

1. Test the seven upgrade overrides in a fresh mission, one group at a time, and restore all to `-1` before saving or changing missions.
2. Test `ProjectilesEnabled` during a normal ranged-enemy encounter and then during one boss phase.
3. Test the harmless visual/diagnostic group: `Display state`, current navmesh polygon, clear debug polygons, boss locators, and Venom bell states.
4. Test `AutoWebZip` separately and record the exact movement/input context in which it activates.
5. Keep DeathPlane, AI tweaker mode, and encounter auto-kill thresholds in an Experimental page with a one-button restore-defaults action.

Do not add a candidate to the normal menu merely because the executable reads it. Promote it only after confirming visible behavior, reliable restoration, and mission-transition safety.
