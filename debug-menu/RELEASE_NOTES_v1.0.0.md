# FoFDev Runtime Menu v1.0.0

Gameplay-accepted release for the supported 32-bit executable.

## Features

- `F1`: open or close the overlay.
- `F2`: toggle player invincibility against enemy attacks.
- `F3`: toggle one-hit kill for player attacks against enemies.

## Compatibility gate

- Executable: `Game.FoFDev.SkipStartup.v10.exe`
- Required executable SHA-256:
  `4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6`

The runtime damage hook is not installed for any other executable hash.

## Acceptance

Verified in game on 2026-10-20:

- F2 enabled: enemy hits do not damage the player.
- F2 disabled: normal incoming damage returns.
- F3 enabled: player hits kill enemies in one hit.
- F3 disabled: normal outgoing damage returns.

Null-attacker, equal-side, and observed self-damage events pass through without
modification.

## Installation

Copy `d3d9.dll` beside the supported game executable. Remove that DLL to disable
the overlay. No game executable bytes are modified.

## Reproducible source snapshot

The release source includes the official MinHook 1.3.4 sources and builds with
the project-local w64devkit GCC 16.2.0 toolchain by running `build.ps1` from the
`source` directory in the preserved project layout.
