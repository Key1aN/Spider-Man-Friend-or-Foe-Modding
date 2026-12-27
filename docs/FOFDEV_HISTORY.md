# FoFDev

Current status: user-accepted hash-gated startup bypass plus a Dear ImGui-based
native runtime menu and reusable Event Probe under `runtime-menu/`.

`tools/build_skip_startup_v8.py` is the accepted Priority 1 builder. It creates
`Game.FoFDev.SkipStartup.v8.exe` from the supported retail `Game.exe` without
overwriting it. The patch recognizes only the five dedicated startup-logo path
pointers, prevents the Columbia and merchandise FEN screens from being
constructed, and takes the legal screen's native timer-expired route while
retaining its readiness guard.

The user tested v8 in-game and selected it as the best clean intro-skip build.
Its SHA-256 is
`1A492E77238DD8B486C0E8BEFE91CBCFD2BD80E15C053772C4520D1C56FB9A3A`.
Do not distribute the superseded experimental versions.

The V10 runtime source now includes F1-F3 accepted combat tools, a revised F4
current-roster encounter-kill candidate, the native mode-6 F5 sequence exit,
persistent pause-on-menu ownership, a read-only actor inspector, an experimental
over-the-shoulder camera, and F6-F12 event-research controls. The new ImGui,
pause, camera, F4, F5, and progression paths retain explicit pending-runtime-
acceptance labels until controlled in-game tests pass.
