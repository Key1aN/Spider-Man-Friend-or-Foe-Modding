# Spider-Man: Friend or Foe PC Modding and Reverse-Engineering Project

**Project status:** Active research
**Platform:** PC
**Last updated:** September 9, 2026
**Current toolkit:** FoF Research Toolkit v0.1.0

## Project goal

Build a native modding pipeline for the PC version of *Spider-Man: Friend or
Foe* that can eventually:

- extract original textures, models, skeletons, animations, levels, and related
  resources;
- export characters to a standard format such as glTF for inspection and
  editing;
- replace or add playable characters while preserving rigs and animations;
- rebuild matching `.data` and `.dict` files safely;
- support deeper level and gameplay modifications where the engine permits it.

NinjaRipper captures can be used as visual references during research, but
runtime captures are not authoritative assets. They generally lose original
resource names, skeleton hierarchy, skinning data, animation tracks, material
relationships, and archive metadata. The primary goal is therefore native
archive extraction and reconstruction.

## Current conclusion

The PC game is moddable, but it does not have a mature public SDK or a known
complete archive toolchain. Simple visual and runtime modifications are already
possible. Native character, animation, level, and gameplay changes require
reverse-engineering the paired `.data` and `.dict` formats.

No credible, publicly documented source-code leak, SDK, matching debug-symbol
release, or complete decompilation has been identified for *Friend or Foe*.
Review or prototype builds are compiled builds, not source code.

## What is already proven

### 1. The game uses paired resource files

The PC data tree contains matching files such as:

```text
spiderman.data
spiderman.dict
venom.data
venom.dict
gameworld.data
gameworld.dict
```

The `.dict` file is not simply a compressed filename directory. Evidence shows
that it is an allocation, description, and relocation instruction stream used
to reconstruct serialized objects from the matching `.data` file.

### 2. Dictionary header structure

All confirmed values are little-endian.

| Offset | Size | Confirmed or current interpretation |
|---:|---:|---|
| `0x00` | 4 | Magic `0xA9F32458` |
| `0x04` | 4 | Format/version value; `0x104` and `0x108` observed |
| `0x08` | 4 | Root-resource count |
| `0x0C` | 4 | Exact length of the matching `.data` file |
| `0x10` | 64 | Eight `(segment_size, alignment)` pairs |
| `0x50` | remainder | Fixed 12-byte instruction stream |

The eight segment sizes add up exactly to the matching `.data` length. Physical
segment offsets are cumulative.

For the legal PC demo's Spider-Man character archive:

| Segment | Physical offset | Size | Alignment |
|---:|---:|---:|---:|
| 0 | `0x000000` | `0x0EA000` | `0x10` |
| 1 | `0x0EA000` | `0x110000` | `0x08` |
| 2 | `0x1FA000` | `0x000000` | `0x00` |
| 3 | `0x1FA000` | `0x001568` | `0x04` |

The nonzero sizes total `0x1FB568`, exactly matching `spiderman.data`.

### 3. Dictionary instruction structure

Every tested dictionary body divides cleanly into 12-byte instructions:

```c
struct FoFDictInstruction {
    uint32_t opcode;
    uint32_t argument;
    uint32_t value;
};
```

The opcode contains several bit fields. The current analyzer exposes:

```text
high byte       = opcode >> 24
resource family = (opcode >> 8) & 0xFFFF   // tentative name
operation       = opcode & 0xFF
```

The complete virtual-machine semantics have not yet been decoded. However,
individual instructions have been matched to real physical resource blocks.
For example, a Tokyo `gameworld.dict` instruction is:

```text
opcode    argument  value
0401B603  003F4970  000004E0
```

The associated block begins at `.data+0x4E0`, which is also the position of the
first DDS resource in that archive. This directly links dictionary operations
to resource ranges inside `.data`.

### 4. Original resource names are recoverable

`Data/art/hashid.bin` has been decoded as:

```c
uint32_t entry_count;

struct HashNameEntry {
    uint32_t resource_hash;
    uint32_t string_offset;
} entries[entry_count];

char null_terminated_string_blob[];
```

Each `string_offset` is relative to the beginning of the string blob. The demo
contains 6,968 mappings.

Examples:

| Hash | Resolved resource name |
|---:|---|
| `0x6F08F6E9` | `spiderman/spider_head` |
| `0x605DF35A` | `spiderman/maskweb_arm` |
| `0x5DEFFC9A` | `spiderman/envmap_eye` |
| `0xB917450A` | `spiderman/envmap_spandex` |
| `0xF0FE82D1` | `spiderman/maskweb_torso` |
| `0xD4D1CAEF` | `spiderman/spider_leg` |

### 5. Native DDS extraction is solved

Repeated 0x20-byte texture descriptors contain these useful fields:

| Relative offset | Size | Interpretation |
|---:|---:|---|
| `+0x00` | 4 | Name hash resolved through `hashid.bin` |
| `+0x04` | 4 | Width in low 16 bits and height in high 16 bits |
| `+0x14` | 4 | DDS offset relative to the local block base |
| `+0x18` | 4 | Exact complete DDS length |

The stored resources are already complete DDS files with their headers and mip
levels. They do not need reconstructed headers. A scan of the legal PC demo
found 666 valid DDS resources across 40 archives.

## FoF Research Toolkit v0.1.0

The current dependency-free Python toolkit can:

- validate a `.dict` header and its matching `.data` size;
- calculate all eight physical segment boundaries;
- parse and display every 12-byte dictionary instruction;
- decode `hashid.bin` into original resource names;
- detect supported embedded DDS resources;
- associate DDS resources with their serialized texture descriptors;
- extract textures losslessly using original names when available;
- generate JSON manifests containing offsets, sizes, dimensions, formats,
  hashes, descriptor locations, block bases, and naming confidence;
- scan a complete PC `Data` directory;
- operate without third-party Python packages.

The toolkit is deliberately read-only. It does not currently replace files or
repack archives.

### Basic commands

Inspect one pair:

```bash
python fof_tool.py info path/to/spiderman.data
```

Extract textures:

```bash
python fof_tool.py extract-textures path/to/spiderman.data \
  --hashid path/to/Data/art/hashid.bin \
  --output extracted_spiderman
```

Print dictionary operations:

```bash
python fof_tool.py dict-ops path/to/spiderman.dict \
  --start 0 \
  --count 120
```

Scan all matching archives:

```bash
python fof_tool.py scan path/to/Data \
  --hashid path/to/Data/art/hashid.bin \
  --output fof_scan.json
```

## Modding feasibility

| Modification | Current feasibility | Notes |
|---|---|---|
| Texture extraction | Working | Native DDS files and names are recovered |
| Texture replacement | Experimental | Equal-size in-place replacement is the safest first test |
| Cutscene replacement | Feasible | Loose `.BIK` replacement is already used by community mods |
| Resolution/framerate fixes | Feasible | Runtime DLL/configuration approaches exist |
| Static model reference | Feasible | Runtime ripping works but loses authoritative structure |
| Native mesh export | In progress | Vertex/index descriptors must be identified |
| Rigged-character export | Not yet | Skeleton and skin-weight formats remain unknown |
| Animation export/import | Not yet | Track layout and compression remain unknown |
| New playable character | Not yet | Requires mesh, rig, animation, references, and rebuilding |
| Level extraction/editing | Not yet | Gameworld resource families must be mapped |
| Full `.data` rebuilding | Not yet | Segment allocation and relocation invariants must be proven |
| Full `.dict` rebuilding | Not yet | Complete opcode grammar must be decoded first |

## Safe texture-editing constraints

Until proper rebuilding exists, an in-place DDS experiment should preserve:

- width and height;
- FourCC or pixel format;
- mip count;
- total byte length;
- original source offset.

Never test against the only copy of an archive. A texture that is smaller or
larger can shift later resources and invalidate references even if the DDS is
otherwise valid.

## Reverse-engineering plan

### Phase 1 — Retail validation

1. Verify the exact PC executable and regional/version metadata.
2. Compare retail dictionary headers and opcode families with the demo.
3. Run the read-only scanner over all retail pairs.
4. Confirm that texture descriptor and `hashid.bin` layouts are unchanged.

### Phase 2 — Native mesh extraction

1. Compare multiple character archives with different mesh complexity.
2. Locate probable vertex and index buffers using alignment, stride, range, and
   repeated-structure analysis.
3. Match native geometry against a NinjaRipper capture to validate vertex count,
   topology, UVs, normals, and submesh boundaries.
4. Trace the corresponding resource-family/opcode handlers in `Game.exe`.
5. Export the first static mesh to OBJ or glTF.

### Phase 3 — Skeleton and skinning

1. Identify bone-name hashes and hierarchy records.
2. Determine local transforms, bind pose, inverse-bind matrices, and coordinate
   conventions.
3. Locate per-vertex bone indices and weights.
4. Export a correctly posed, rigged glTF character.

### Phase 4 — Animation

1. Map animation dictionaries and linked animation archives.
2. Determine channel-to-bone references.
3. Decode translation, rotation, scale, keyframe timing, and compression.
4. Validate animation playback against captured footage.
5. Export and reimport one unchanged animation as a round-trip test.

### Phase 5 — Rebuilding and replacement

1. Rebuild an archive without edits and require byte-identical output where the
   format permits it.
2. If exact identity is impossible, require semantically identical segment and
   relocation behavior.
3. Add equal-length DDS replacement first.
4. Add controlled resource resizing with recalculated block offsets.
5. Generate matching `.dict` allocation and relocation instructions.
6. Test one modified character archive before attempting new resources.

### Phase 6 — New characters, levels, and gameplay

1. Clone a known playable-character resource graph.
2. Replace its mesh and textures while retaining a compatible skeleton.
3. Update name hashes and cross-resource references.
4. Add or redirect animation sets and gameplay configuration.
5. Investigate `area.script.bin`, `.byte_code`, configuration tables, and
   executable logic for level and gameplay systems.

## Required files for the next phase

From an unmodified retail PC installation, provide a ZIP containing:

```text
Data/art/characters/spiderman.data
Data/art/characters/spiderman.dict
Data/art/hashid.bin
Game.exe
```

One contrasting character pair is also strongly recommended:

```text
Data/art/characters/venom.data
Data/art/characters/venom.dict
```

or:

```text
Data/art/characters/greengoblin.data
Data/art/characters/greengoblin.dict
```

Keep filenames and relative directories unchanged. Do not modify or recompress
the individual resources before creating the ZIP. The original executable is
particularly useful because its resource-loader handlers can reveal the exact
meaning of dictionary opcode fields.

## Validation rules

Every claimed format field should pass at least one of these tests:

1. **Cross-file consistency:** the interpretation works across unrelated
   characters, effects, animations, and gameworld files.
2. **Boundary consistency:** calculated ranges remain within the appropriate
   declared segment.
3. **Size consistency:** calculated resource sizes end exactly at the next
   aligned resource or declared block boundary.
4. **Runtime consistency:** the game loads a controlled modification without
   crashes, corruption, or silent fallback.
5. **Visual consistency:** exported geometry, textures, rigs, and animations
   reproduce the original appearance and motion.
6. **Round-trip consistency:** extracting and rebuilding an unchanged archive
   produces byte-identical or demonstrably equivalent output.

Field names remain tentative until supported by multiple forms of evidence.
Adjacency alone is not proof that two values have related purposes.

## Public research references

- [Original ZenHAX `.data`/`.dict` discussion](https://zenhax.com/viewtopic.php%40t%3D4359.html)
- [Later ZenHAX reverse-engineering discussion](https://zenhax.com/viewtopic.php%40t%3D16782.html)
- [Archived ResHax discussion](https://reshax.com/topic/14393-spider-man-fof-data-dict/)
- [Partial historical QuickBMS attachment](https://reshax.com/files/file/2133-spiderman_friendorfoe_pc_datazip/)
- [GameBanana Friend or Foe mod hub](https://gamebanana.com/games/8688)
- [PCGamingWiki community fix](https://community.pcgamingwiki.com/files/file/3759-spider-man-friend-or-foe-fix/)
- [The Models Resource game page](https://models.spriters-resource.com/pc_computer/spidermanfriendorfoe/)

The historical QuickBMS attempt only extracted an initial group of DDS
textures and did not decode the dictionary or provide complete repacking. The
current project treats it as prior research rather than a complete solution.
