# Controlled spawning research (V10)

Target: `Game.FoFDev.SkipStartup.v10.exe`, MD5 `490f961eee555fcf8c425e1992b79446`.

## Confirmed static path

- `0x004F110E` handles the scripted `spawn_minions` sequence and resolves named
  markers such as `Spawn1` through `Spawn8`.
- `0x00500AD3` searches ten entries at `0x006A8808`, stride `0x58`. Each
  entry's `+0x50` pointer is a loaded character resource whose character ID is
  stored at resource `+0x90`. A missing resource returns null.
- `0x0045CE3A` is the next native world/object-manager step. It creates or
  acquires the actor, links it into an engine-owned list, and returns a
  three-word actor handle.
- The scripted path then performs actor virtual calls, post-create setup via
  `0x0045BB8D`, and a script-owner callback. A second path at `0x00500F03`
  corroborates the same resource lookup and actor creation sequence.

## Safety decision

The construction convention is now recovered from V10 assembly: the loaded
resource is passed in `EAX`, the game manager in `ECX`, and a three-word result
handle, position, and zero flag on the stack. `0x0045CE3A` returns with `RET 0xC`.

The Actors tab exposes the ten live resource slots and tracks at most six live
actors. Runtime logs showed the game cycling through exactly six native actor
objects, and the retail `spawn_minions` state also initializes six actor entries.
The seventh creation is rejected by the native pool; increasing only FoFDev's
counter would not increase engine capacity. The test uses the same post-create
virtual calls observed in the game's general-purpose creation path. Cleanup never calls
a destructor or frees memory directly; it sends only the tracked actor through
the already-verified native damage/death dispatcher, allowing the engine's AI,
render, encounter, and script lifecycle to process the death normally.

V10's character-name table begins at `0x0058A410`; character IDs index it
directly. The menu shows those internal names beside IDs in both the loaded
resource and tracked actor tables. For example, ID 26 is
`Large_Minion_Island_v2`.

## Next trace

Run a controlled in-game acceptance pass in a normal encounter: select a loaded
minion resource, spawn up to six actors, confirm position/AI/rendering, remove them, and
verify encounter progression and a subsequent level load. Static analysis and
build success do not establish that runtime acceptance.
