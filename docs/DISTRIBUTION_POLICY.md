# Distribution policy

This is a source-and-documentation repository, not a game distribution or mod
pack containing retail data.

## Included

- First-party source code, tests and build scripts.
- Compact address maps, hashes, research notes and tabular findings needed to
  reproduce or continue the work.
- Open-source dependencies required to build the runtime menu, with licenses.
- A bundled open-source Three.js runtime used by the local viewer.

## Excluded

- Retail or patched executables and DLLs.
- `.data`, `.dict`, `.dds`, `.bik`, `.xwb`, `.xex`, models, textures, audio,
  video, localization payloads and other extracted/converted game assets.
- Built Mysterio baselines, even when small or modified.
- Saves, registry exports, user profiles, screenshots and personal paths.
- Process snapshots, crash dumps, debugger logs and trace captures.
- Ghidra projects/databases, compiler toolchains, Python environments,
  `node_modules`, caches, build directories and generated packages.

Generated mod files belong in ignored local output directories. A release may
publish source and checksums; distributing a generated payload requires a
separate rights and provenance review.
