# Friend or Foe Model Viewer

A small, read-only model and animation viewer for the PC version of
*Spider-Man: Friend or Foe*.

## Start

Double-click `run_viewer.bat`. The viewer detects the game in the adjacent
`Game Files` folder and opens in the default browser. You can also drag a game
folder onto the batch file or pass its path on the command line.

For a self-contained Windows copy, run `build_windows.bat`, then use
`dist/FoFModelViewer/FoFModelViewer.exe`. Keep that folder intact when moving
it. If the game is not beside the viewer, drag the game's root folder onto the
EXE.

The viewer never modifies `.data`, `.dict`, or `hashid.bin`. It reads model
buffers, the native character hierarchy, skin weights, and animation tracks
directly from the retail archives.

## Current format coverage

- Character archives with PC `0x01B0` render buffers
- Native `0x0180` skeleton names, hierarchy, and bind positions
- `0x0170` animation discovery
- 8-bit, 12-bit packed, and 16-bit quaternion rotation tracks
- Root translation tracks

Textures and non-character world archives are deliberately deferred from this
first build so navigation and animation playback stay lightweight.
