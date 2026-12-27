# Project status

Snapshot date: 2026-12-28. Runtime claims below come from the existing project
records; anything marked pending must be rechecked in the game before promotion.

| Area | State | Evidence / next action |
|---|---|---|
| Retail target identity | Confirmed | Exact PE metadata, `SKU=NA`, English resource and SHA-256 are in `docs/GAME_BUILD.md` |
| Intro skip | Accepted | V8 was selected as the clean user-accepted bypass; V10 is the current development derivative |
| F1 overlay | Accepted | Native D3D9/ImGui menu used in live sessions |
| F2 invincibility | Accepted | Controlled regression showed only player-side damage blocked while enabled |
| F3 one-hit kill | Accepted | Controlled regression showed only hostile targets killed while enabled |
| F4 current-encounter kill | Pending | Ten-slot pool logic is structurally validated; needs a multi-enemy live test |
| F5 cutscene exit | Pending | Correct native mode-6 exit wrapper is installed; needs a live sequence test |
| Progression / next boss | Pending | Native selector and transition path reconstructed; test saves, level load and Nepal override |
| Playground | Blocked by missing initialization | Disabled after campaign route crash and incomplete Debug Start lifecycle |
| Camera override | Pending | Matrix hook is statically supported; needs visible gameplay acceptance |
| Event Probe | Partial | Self-test and smoke test passed; real user-driven event capture remains |
| Debug registry | Curated | 100 live-backed entries shown; 748 registry records are not all proven cheats |
| Model/animation viewer | Working source | Read-only local web app; rerun against a clean user-supplied installation |
| Archive toolkit | Working source | Parser/extractor tests pass; write/repack support intentionally absent |
| Mysterio Prototype 3 | Partial runtime success | Colored body loads and animates; cape remap and dome merge rejected |
| Mysterio Prototype 3S | Structurally verified | Compact boss-shot transplant built; current appearance/combat acceptance should be rechecked |
| Mysterio Kit orb | Pending acceptance | Uses player-owned Goblin2 Razor Bat behavior and transplanted presentation |
| Mysterio Kit teleport | Pending acceptance | Position wrapper/cooldown implemented; verify facing, collision and distance |
| Remaining Mysterio moves | Research required | Capture through Mysterio Lab/Event Probe, then rebuild on player-owned systems |

## Canonical work streams

- General debug menu: `debug-menu`
- Executable patch builders: `tools/executable-patches`
- Mysterio feature area and archive carrier: `debug-menu/mysterio`
- Mysterio playable framework: search `MYSTERIO KIT` in
  `debug-menu/runtime_menu.cpp`
- Model/action visualization: `FoFModelViewer`
- Native investigation helpers: `debug-menu/research-tools`,
  `debug-menu/research`, and `analysis`

The `main` branch is the complete source-of-truth. Use short-lived feature
branches for new work and merge them back after validation; long-lived branches
that each hide a different component make AI handoff harder and are discouraged.
