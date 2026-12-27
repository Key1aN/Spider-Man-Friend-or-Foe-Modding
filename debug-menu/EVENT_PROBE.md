# FoFDev Event Probe / Runtime Snapshot

The Event Probe is built into the hash-gated `d3d9.dll` but is independent of
the gameplay cheats. It continuously keeps an eight-second, 100 ms ring buffer
so a marker preserves the state from before the key was pressed.

## In-game keys

| Key | Action |
|---|---|
| F6 | Baseline / before event |
| F7 | Event start |
| F8 | Event active |
| F9 | Event end and automatic export/diff |
| F10 | Toggle configured instruction-writer tracing |
| F11 | Reload `FoFDev-event-probe.ini` (also disables writer tracing) |
| F12 | Export the current markers and ring without ending an event |

The **Mysterio Lab** uses a simpler retrospective workflow. While fighting,
press F12 once when you recognize a move or see its projectiles. F12 creates a
fresh capture containing the previous eight seconds; no precise start or end
timing is required. Afterward, open F1, select the move, enter what you saw, and
save the note into that capture. The optional compact HUD shows this reminder
while leaving gameplay controls available.

The lab also reuses the retail game's animation debug path. It reads each
hostile character's current animation record and calculated clip duration,
logs animation transitions, and automatically brackets/exports animations that
match the known Mysterio move list. The menu shows observed runtime separately
from the clip duration. This removes timing and move-name recognition from the
player workflow; the player only needs to explain the visible result. F12 stays
available when an effect is important but its animation name is not recognized.

Use the markers for any short state change: a cutscene, encounter completion,
checkpoint, door, boss intro, camera takeover, or input lock. For long events,
F6/F7/F8/F9 marker snapshots remain available even after the prehistory ring
has rolled forward.

## Output

Captures are written beside the DLL under:

`FoFDev-event-probe/sessions/<timestamp>/`

Each session contains:

- exact binary memory for every marker;
- `ring-history.bin` plus its offset/index CSV, preserving pre-keypress bytes;
- `automatic-diff.csv`, classifying event-only changes, monotonic counters,
  and temporary pointer switches;
- live candidate changes;
- instruction addresses and frame-pointer call stacks for configured writes;
- staged Markdown research notes and a known-address candidate CSV.
- `observer-notes.csv`, containing the selected move, its question, and the
  player's description of what happened on screen.

`render_callback` is explicitly a D3D callback ordinal, not a claimed engine
simulation frame. QPC and Win32 tick timestamps are also recorded.

## Configuration and safety

Copy `FoFDev-event-probe.ini` beside the installed DLL. Built-ins cover the
stable engine-global block, manager, world context, gameplay state, and all
eight current encounter entity slots. The INI adds arbitrary ranges, pointer
chains, live candidates, and writer watches.

Writer tracing uses guarded memory pages and is intentionally off by default.
Keep watch ranges narrow, enable it only around the event, and disable it with
F10 immediately afterward. A hot page can generate substantial tracing load.

All automatically suggested addresses remain low-confidence candidates. Do
not promote them into `docs/KNOWN_ADDRESSES.md` until repeated runtime captures
and static/control-flow evidence agree.
