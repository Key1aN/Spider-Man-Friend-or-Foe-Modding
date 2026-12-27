# Spider-Man: Friend or Foe PC Research Toolkit

This is a read-only research tool for the PC version's paired `.data` and
`.dict` resource files. Version 0.1 extracts embedded DDS textures losslessly,
resolves their original names through `art/hashid.bin`, records their source
offsets, and exposes the dictionary instruction stream for further reverse
engineering.

Current research builds also locate canonical hashed Biped skeleton name
tables, compare carrier-rig compatibility, decode PC model groups, and export
native position/index geometry to Wavefront OBJ.

It does **not** modify or repack archives yet.

## Confirmed format facts

- A `.dict` begins with little-endian magic `0xA9F32458`.
- Its header is `0x50` bytes.
- Header offsets `0x10..0x4F` contain eight `(segment_size, alignment)` pairs.
- The eight segment sizes add up exactly to the matching `.data` file size.
- The rest of every tested `.dict` is a stream of fixed 12-byte instructions:
  `(opcode, argument, value)`.
- `art/hashid.bin` begins with an entry count, followed by `(hash, string_offset)`
  pairs and a null-terminated UTF-8 string blob.
- Texture descriptors contain a resource-name hash, packed width/height,
  a block-relative offset, and the exact DDS size. The archived texture itself
  is already a complete DDS file, including its header and mip levels.

These observations were validated against the legal multilanguage PC demo.
Retail archives should be checked before any write support is attempted.

## Requirements

- Python 3.10 or newer
- No third-party packages

## Usage

Inspect one archive pair:

```bash
python fof_tool.py info path/to/spiderman.data
```

The tool automatically looks for `spiderman.dict` next to it and walks upward
for `hashid.bin`. Paths can also be supplied explicitly:

```bash
python fof_tool.py info path/to/spiderman.data \
  --dict path/to/spiderman.dict \
  --hashid path/to/art/hashid.bin \
  --json spiderman_manifest.json
```

Extract textures and write a manifest:

```bash
python fof_tool.py extract-textures path/to/spiderman.data \
  --hashid path/to/art/hashid.bin \
  --output extracted_spiderman
```

Print dictionary instructions:

```bash
python fof_tool.py dict-ops path/to/spiderman.dict --start 0 --count 120
```

Compare a source rig with candidate playable carriers:

```bash
python fof_tool.py compare-rigs path/to/mysterio.data \
  path/to/greengoblin.data path/to/blackcat.data \
  --hashid path/to/art/hashid.bin
```

Export a native PC model group to OBJ:

```bash
python fof_tool.py extract-obj path/to/mysterio.data \
  --hashid path/to/art/hashid.bin --group 0 \
  --output mysterio_group0.obj
```

The OBJ exporter currently exports positions and triangle-strip topology. It
does not yet export UVs, normals, skeletons, or weights. Skin streams have been
identified, but local bone-palette mapping is still under investigation.

Scan every archive pair under a Data directory:

```bash
python fof_tool.py scan path/to/Data \
  --hashid path/to/Data/art/hashid.bin \
  --output demo_scan.json
```

## Safe texture-editing experiment

The current tool only extracts. For an early in-place experiment, preserve all
of these properties when editing a DDS:

- dimensions
- FourCC/pixel format
- mip count
- total byte length

Changing archive sizes or offsets is unsafe until the dictionary relocation
program and every affected resource reference are understood. Always test on a
copy of the original pair.

## Research roadmap

1. Validate the header and instruction grammar against retail PC archives.
2. Decode opcode high-byte/pool semantics and resource-family identifiers.
3. Identify mesh vertex/index buffers and their serialized descriptors.
4. Identify skeleton, skin-weight, and animation blocks.
5. Export a character to a standard interchange format such as glTF.
6. Prove byte-identical unpack/rebuild round trips.
7. Add constrained replacement, then full repacking.

NinjaRipper captures remain useful as visual references, but they are not used
as authoritative rigged assets in this pipeline.
