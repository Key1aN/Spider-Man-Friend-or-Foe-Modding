# Friend or Foe live-debug bridge

This project-local bridge is hash-gated to the supplied 32-bit PC build of
Spider-Man: Friend or Foe and the verified FoFDev Skip Startup V10 derivative.
Its menu changes only guarded, registered engine tuning bytes and does not edit
the executable or save files.

**Withdrawn:** live gameplay testing showed that the three registered tuning
bytes do not affect the retail damage pipeline. Write attempts are now blocked.
Use the native in-game overlay under `debug-menu`; the bridge menu is
retained only for low-level inspection and snapshot commands.

Supported builds:

- Retail SHA-256: `E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A`
- Skip Startup V10 SHA-256: `4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6`
- PE machine: x86 (`0x14C`)
- preferred image base: `0x00400000`

Double-click `Start-Bridge.cmd` to launch Skip Startup V10 and open the numbered
runtime menu. If the game is already running, use:

```powershell
powershell -ExecutionPolicy Bypass -File .\FofLiveDebug.ps1 -Mode menu
```

Core commands:

- `menu` - open the numbered runtime menu.
- `cheats` - show all guarded gameplay switches.
- `status` - process ID, module base, image size, and responsiveness.
- `invuln on|off|status` - guarded access to the engine's registered
  `Invincible Good Guys` tuning boolean.
- `health on|off|status` - guarded access to `Infinite health for good guys`.
- `onehit on|off|status` - guarded access to `Death Blow`. The menu labels this
  experimental until enemy-only behavior is confirmed in combat.
- `mysterio` - create a focused live dump and report actor rig, cape-chain,
  helmet attachment, and helmet material evidence.

Rig signatures and cape hash records can remain cached after changing stages.
The focused report therefore labels them as signatures/candidates; compare a
fresh-process boss capture with a fresh-process sidekick capture before calling
an object active. Helmet attachment absence is stronger evidence because the
standalone helmet resource hash disappears entirely from the sidekick capture.
- `modules` - loaded modules and runtime bases.
- `regions` - committed memory map.
- `read ADDRESS LENGTH` - hexadecimal and ASCII memory view.
- `u32 ADDRESS` - read a 32-bit value.
- `ptr ADDRESS OFF1,OFF2` - follow a 32-bit pointer chain.
- `scan ADDRESS LENGTH "AA BB ?? CC"` - wildcard byte-pattern scan.
- `watch ADDRESS SECONDS` - log changes to a 16-byte range.
- `snapshot ADDRESS LENGTH NAME` - save a memory range for offline comparison.

Logs and snapshots remain inside this folder. Room advance and boss routing are
not exposed yet: those require verified transition/state controls, not guessed
teleports or save writes.

## Known startup conflict

Repeated crash dumps showed an early access violation in `msvcr80.dll` while
`RTSSHooks.dll` was injected. With RivaTuner Statistics Server temporarily
closed, the same game and mod build remained running and responsive. The
bridge now warns whenever RTSS or NVIDIA overlay modules are present. Close
RTSS for Friend or Foe debugging sessions; no permanent RTSS setting change is
required.
