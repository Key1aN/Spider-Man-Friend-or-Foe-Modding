# Repository instructions for coding agents

Read `AI_CONTEXT.md`, `PROJECT_STATUS.md`, and `docs/GAME_BUILD.md` before
editing. Work only with user-supplied local game files; never copy game payloads
into this repository.

Keep changes inside the relevant component. Preserve hash gates, byte guards,
backups and rollback paths. If an address or structure is not proven for the
canonical executable, label it unknown or experimental. Do not describe a build,
decompile, or structural parser result as visible in-game acceptance.

Run `python scripts/audit_repository.py` and the archive-toolkit unit tests
before committing. For runtime changes, also build the x86 proxy and report the
resulting DLL hash, then obtain a controlled in-game acceptance result before
marking the feature working.
