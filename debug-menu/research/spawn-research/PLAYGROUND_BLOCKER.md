# Playground research checkpoint

Status: paused and disabled in the active runtime.

The guarded Debug Start experiments confirmed:

- Playground is destination-table index 98 (`0x62`), record `0x005847FC`.
- Retail Debug Start is front-end screen 63 with vtable `0x0056C338`.
- The screen can be registered through `0x004E5FFF` and opened through the
  manager-owned path at `0x004987C7`.
- Suit, sidekick, destination, and special start mode 2 can be written through
  the retail-owned setup path.
- Completing that path advances into the loader, but the run then faults at
  `0x004D97F5`. The loader obtains the current world-location entry from the
  world state and dereferences its `+0x88` member; that entry is null in the
  reconstructed startup lifecycle.

Do not re-enable Playground by skipping the faulting instruction or by directly
calling the campaign transition. Resume only when the missing world/location
and character-resource initialization has been reconstructed and accepted in a
fresh in-game test.

Stable active renderer baseline:
`d3d9.pre-debugstart-no-pause.D80470FE.dll`, SHA-256
`D80470FE7101DBEDEECC4E13327ACEDEA80F4AD495C5F8C6E08B7763767F2B4F`.
