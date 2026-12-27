# Contributing

Open a focused branch from `main` and keep one subsystem per change. Update
`PROJECT_STATUS.md` only when the evidence level actually changes.

Before committing:

```powershell
python scripts\audit_repository.py
python -m unittest discover -s fof-research-toolkit\tests -v
```

For native runtime changes, also build the 32-bit proxy, record its SHA-256 and
perform a controlled in-game test against the exact supported executable.
Include rollback instructions and report regressions separately from expected
behavior.

Do not submit game files, derived assets, build outputs, dumps, logs, toolchains
or personal paths. Keep third-party code under its original license.
