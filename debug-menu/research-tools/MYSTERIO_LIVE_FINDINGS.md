# Mysterio live comparison

Capture date: 2026-10-02

Both captures came from PID 23280 in one game session. The first capture was
taken during the final Mysterio boss fight. The second was taken after loading
the playable Mysterio-on-Goblin2 sidekick into a normal stage.

## Confirmed differences

- The boss capture contains the complete contiguous 68-bone Mysterio rig at
  virtual address `0x054BDA6C`.
- The playable capture instantiates Goblin2's contiguous 57-bone rig at
  `0x05492FC8` and `0x0567CEBC`.
- Mysterio's additional rig members are 14 cape-chain bones plus `spine3`.
- The boss has live cape-chain records at `0x08CE609C` and nearby addresses.
  Successive chain members are `0x44` bytes apart.
- The boss capture contains live `mysterio/myst_helmet` references at
  `0x08D19C20`, `0x08D19C60`, `0x08D19C68`, and `0x095D8E9C`.
- The playable capture contains no `mysterio/myst_helmet` hash reference at
  all. Its standalone helmet model/texture group is therefore not loaded.
- The generic `mysteriohelmet` material hash exists in both captures, so the
  missing helmet is a model-group instantiation problem, not merely a missing
  material.

## Consequence

The playable archive currently transplants Mysterio's visible body buffers,
materials, textures, and companion model data, but actor construction still
selects Goblin2's playable skeleton and secondary-model set. Cape correction
requires changing the instantiated rig to preserve the real chain hierarchy.
Helmet correction requires loading and attaching Mysterio's standalone helmet
group; inserting its unskinned vertex layout into the primary skinned group is
not compatible with the renderer.

## Hybrid-rig runtime limits

Prototype 4 replaced Goblin2's ordered rig with Mysterio's 68 entries. It
loaded, but Goblin2 animations wrote transforms by numeric index and exploded
the body because the two orders differ.

Prototype 5 preserved all 57 Goblin2 entries and appended the 15 Mysterio-only
entries, producing 72 bones. Stage loading crashed at `Game.exe+0x3EE98` while
copying a 12-byte per-bone value into a fixed stack array; the destination was
the stack guard at `0x001A000C`. The playable path therefore cannot accept 72
bones. The next candidate must remain at 68: repurpose Goblin2's four fixup
slots and append only eleven new entries.

## Captures

- `boss-mysterio-20261002-181652-pid23280.dmp`
- `playable-mysterio-20261002-182000-pid23280.dmp`
- `20261002-181822-boss-cape-runtime-0x08CE5B00.bin`
- `20261002-181822-boss-helmet-runtime-0x08D19000.bin`
- `20261002-182056-playable-rig-a-0x05492000.bin`
- `20261002-182056-playable-rig-b-0x0567C000.bin`
