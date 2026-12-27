# Reverse-engineering test journal

## 2026-10-02 — Workspace reconnaissance

**Hypothesis:** Prior work may already provide proven tools, backups, and live
evidence that should not be duplicated or overwritten.

**Method:** Recursively inventoried the workspace; reviewed all project Markdown
files; identified executable and asset hashes; inspected PE headers/imports;
compared active character archives with preserved originals; ran the existing
toolkit self-tests.

**Result:** Found mature read-only archive tooling, playable-Mysterio prototypes,
verified retail backups, and live memory dumps. All five toolkit tests passed.
The active Goblin2 pair is modified while `Game.exe` remains the supported
retail build.

**Conclusion:** Continue from the existing knowledge base. Hash-gate all runtime
work and never treat the active Goblin2 resources as retail evidence.

## 2026-10-02 — `skip_start` configuration candidate (rejected)

**Hypothesis:** `skip_start = 1` in `ini/fe.ini` bypasses only the startup logo
chain and does not require editing or renaming Bink files.

**Method:** Confirmed that five logo paths form a distinct list in `Game.exe`,
while story/location movies have separate references. Launched the supported
retail-hash `Game.exe` with the current configuration and visually inspected the
first stable rendered state.

**Expected:** No publisher/developer logo playback; reach menu/save continuation
and gameplay normally.

**Actual:** The first observation was invalid because the user manually skipped
the sequence before capture. A clean repeat with no input showed the Columbia
legal/startup screen and subsequent logo content despite `skip_start = 1`.

**Conclusion:** The shipped/configured key is ineffective in this retail path.
Priority 1 remains open.

## 2026-10-02 — Rename five startup Bink files (rejected and restored)

**Hypothesis:** The engine may tolerate absent startup-only movies and advance
to the normal front-end state.

**Method:** Reversibly moved only `publish.bik`, `nlg.bik`, `beenox.bik`,
`marvel.bik`, and `columbia.bik` to `.fofdev-disabled` sidecars. Story,
location, credit, and trailer movies were untouched.

**Actual:** The legal screen still appeared. The game then remained on a black
loading screen instead of advancing.

**Conclusion:** Missing resources do not complete the startup state machine.
The five files were restored and their SHA-256 hashes reverified.

## 2026-10-02 — Empty startup Bink queue (rejected)

**Hypothesis:** Preserving startup initialization while suppressing only the five
calls that append logo paths might let the normal transition handle an empty
queue.

**Method:** Built a separate executable from the supported retail hash. Exactly
25 bytes changed: the five adjacent `CALL rel32` instructions at file offsets
`0x97F80`, `0x97F8A`, `0x97F94`, `0x97F9E`, and `0x97FA8` became NOPs. The
retail `Game.exe` remained unchanged.

**Actual:** The patched process briefly created a window and then exited before
a stable frame could be captured.

**Conclusion:** The downstream code requires a non-empty or normally completed
queue. A valid solution must reach the normal post-logo transition/cleanup path,
not merely omit registration.

## 2026-10-02 — Conditional input-equivalent auto-skip (acceptance pending)

**Hypothesis:** When the active queue entry equals one of the five exact startup
path pointers, branching to the same finalization path reached by a real Skip
input will preserve movie teardown and queue progression. Other Bink movies
must execute the original code.

**Method:** Version 3 hooks VA `0x0049FF18`, after the handler has confirmed its
active state. A 71-byte guarded code cave compares the current queue pointer
against the five startup strings. Matches branch to `0x0049FFE2`, the existing
input-skip finalization path; nonmatches reproduce the displaced instruction
and return to `0x0049FF1E`.

**Actual:** Static disassembly verified all five comparisons, branch targets,
the displaced instruction, and the return path. Runtime launch did not reach a
stable window. Windows Error Reporting recorded `0xC0000005` in `MSVCR80.dll`
while NVIDIA Overlay was active. The overlay helper automatically relaunched
after a temporary close.

**Conclusion:** A clean launch later reached the menu, but user observation
proved this was only a partial success: the engine-driven intro splash and last
startup presentation remained visible. V3 is rejected as a complete solution.

## 2026-10-02 — V4 Bink plus engine-splash completion

**Hypothesis:** The remaining screens are two FEN splash objects outside the
Bink queue. Calling their existing finish paths immediately should preserve
front-end state while removing their timers/presentation.

**Method:** Retained v3's five exact Bink pointer comparisons. Replaced the
entry of the Columbia splash update at VA `0x004A73FA` with a call to the common
screen completion method at `0x00497932`. Replaced the merchandise splash update
at VA `0x004A74C9` with a call to its existing helper at `0x004A752D`, which
keeps its setup side effects before completing the screen. Built a separate,
hash-gated executable; retail `Game.exe` remained unchanged.

**Actual:** Static disassembly validated both replacement call targets and the
Bink code cave. During a controlled launch with no input, the first captured
stable frame was the normal main menu. Neither engine splash was observed.
The process subsequently closed and retail `Game.exe` retained its hash.

**Conclusion:** The user's launch showed that Columbia still rendered and the
merchandise screen merely completed faster. V4 is rejected as a zero-frame
bypass: completing a screen on its first update is still too late.

## 2026-10-02 — V5 pre-construction screen filter (user acceptance pending)

**Hypothesis:** The legal and merchandise FEN screens must be bypassed before
their objects are constructed, rather than completed during their first update.

**Method:** Retained v3's exact five-path Bink handling. Hooked the front-end
bytecode handler's `CreateScreen` call at VA `0x004D912D`. The trampoline reads
the already-pushed screen ID and skips object construction only for IDs 60 and
61, which the factory jump table maps to `splashcolumbia.fen` and
`splashSpideyMerchandise.fen`. Every other ID calls the original routine.

**Actual:** All seven relative branch/call targets were verified after build.
The output was produced from the supported retail hash and has SHA-256
`34ECEDF25E456FEA3D53CA8285A0F51C14A5809D20EBE730474412193FD4DD11`.
A clean no-input launch remained alive and responsive after 12 seconds.

**Conclusion:** Static and process-liveness checks pass. Because frame capture
can miss a transient presentation, the currently open launch requires direct
user observation before Priority 1 is accepted.

## 2026-10-02 — V8 accepted startup bypass

**Method:** Retained the exact five-path Bink handler and the pre-construction
filter for Columbia/merchandise screen IDs 60 and 61. Preserved construction of
the required legal screen, but changed its timer comparison to take the native
expired path while retaining the retail readiness guard and completion call.

**Actual:** Output SHA-256 is
`1A492E77238DD8B486C0E8BEFE91CBCFD2BD80E15C053772C4520D1C56FB9A3A`.
The user tested the builds in-game and reported that v8 works best and is the
best version for skipping the intros.

**Conclusion:** Priority 1 accepted on the supported retail build. V6 and v7
were rejected during runtime testing; v9 was an alternative native-state
experiment and is superseded by the user-selected v8.

## 2026-10-02 — Initial damage-system static lead

**Hypothesis:** Developer tuning entries named `Invincible Good Guys`, `Infinite
health for good guys`, and `Death Blow` may expose safe research toggles and lead
to the real damage pipeline.

**Method:** Located string references and disassembled the three adjacent
registration routines. Confirmed they share a registration call and store
returned values in separate globals.

**Actual:** Live inspection resolved the descriptor layout and verified the
`Invincible Good Guys` descriptor as type `0x00560370`, label pointer
`0x005641F8`, runtime hash `0xD60CFBB3`, and boolean value at `0x0058ED48`.
The value defaults to zero. The live bridge now provides guarded
`invuln on|off|status` commands with write-back verification.

**Conclusion:** The reversible engine tuning toggle is ready for controlled
combat testing. Do not claim Priority 2 complete until player damage, partner
damage, hazards, falls, scripted deaths, and bosses are checked. The underlying
damage pathway is still required before implementing target-specific hooks or
OHK.
