# Spider-Man: Friend or Foe Modding

An unofficial, source-only modding and reverse-engineering workspace for the
North American English PC release of *Spider-Man: Friend or Foe* (2007).

This repository contains the tools, guarded patch builders, in-game debug menu,
model/animation web viewer, archive research code, and the current Playable
Mysterio work. It intentionally contains **no game executable, archives,
textures, models, audio, videos, saves, memory dumps, or prebuilt mod DLLs**.
You must supply your own legally obtained game files.

## Supported retail build

The canonical analysis target is the 32-bit North American PC executable:

| Property | Value |
|---|---|
| File | `Game.exe` |
| File version | `1.0.0.111` |
| Product version | `1.0.0.0` |
| Architecture | PE32 x86 (`0x014C`) |
| Preferred image base | `0x00400000` |
| Language resource | English (United States) |
| SKU | `NA` (North America) |
| Size | `2,320,896` bytes |
| SHA-256 | `E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A` |

See [docs/GAME_BUILD.md](docs/GAME_BUILD.md) before using an address, patch,
or runtime hook.

## Repository map

| Path | Purpose | Current state |
|---|---|---|
| `debug-menu` | General native D3D9/ImGui debug overlay: actors, camera, combat hooks, progression, Event Probe and research utilities | Active; some features still need visible in-game acceptance |
| `debug-menu/mysterio` | Mysterio Lab, Playable Framework context, guarded carrier builders and focused research | A feature area inside the general debug menu, not a separate top-level project |
| `tools/executable-patches` | Hash-gated builders for intro-skip and Debug Start executable derivatives | Source-only; builders never overwrite the retail input |
| `FoFModelViewer` | Read-only local web app for models, skeletons and character animations | Working source; reads the user's archives at runtime |
| `fof-research-toolkit` | Read-only `.data`/`.dict`/`hashid.bin` parser and extraction research | Unit-tested; no repacking support |
| `analysis` | Focused scripts and conclusions needed to resume unresolved work | No Ghidra databases or game-derived payloads |
| `docs` | Build identity, known addresses, test results, decisions and continuation guide | Start here before changing code |

For a fast handoff to another AI or developer, read
[AI_CONTEXT.md](AI_CONTEXT.md) and [PROJECT_STATUS.md](PROJECT_STATUS.md).

## Quick start

### Model and animation viewer

```powershell
FoFModelViewer\run_viewer.bat "D:\Games\Spider-Man - Friend or Foe"
```

The viewer starts a local server and opens the browser. It does not modify the
game archives.

### Archive toolkit tests

```powershell
python -m unittest discover -s fof-research-toolkit\tests -v
```

### Runtime debug menu

1. Put a 32-bit MinGW-w64 compiler on `PATH`, set `FOF_CXX`, or place
   w64devkit at `tools/toolchains/w64devkit`.
2. Run `debug-menu\build.ps1`.
3. Copy the resulting `d3d9.dll` and `FoFDev-event-probe.ini` beside the game.
4. Use the verified V10 derivative described in
   [docs/GAME_BUILD.md](docs/GAME_BUILD.md).

Removing the proxy DLL disables the overlay. Read the component README before
testing because several menu actions are intentionally marked pending.

### Playable Mysterio research

Place the repository beside a `Game Files\Spider-Man - Friend or Foe` folder,
or adapt the documented paths to your own legally obtained installation. The
builders are SHA-256 gated and create output under `debug-menu/mysterio/built`.
They do not include or download retail assets.

## Safety and scope

- Treat every address as build-specific. Refuse an unknown executable hash.
- Back up user files before installation and keep generated outputs untracked.
- Separate static/structural validation from actual in-game acceptance.
- Do not commit retail or derived game payloads. See
  [docs/DISTRIBUTION_POLICY.md](docs/DISTRIBUTION_POLICY.md).
- This is an unofficial fan research project and is not affiliated with or
  endorsed by Activision, Marvel, or the original developers.

First-party source is MIT licensed. Vendored dependencies retain their own
licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
