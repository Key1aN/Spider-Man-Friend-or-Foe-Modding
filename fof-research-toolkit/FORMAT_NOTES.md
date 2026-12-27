# FoF PC `.data` / `.dict` notes

Status: confirmed against the legal PC demo; names for unknown fields remain
deliberately conservative.

## Dictionary header

All integers are little-endian.

| Offset | Size | Current interpretation |
|---:|---:|---|
| `0x00` | 4 | Magic `0xA9F32458` |
| `0x04` | 4 | Format/version value (`0x104` or `0x108` observed) |
| `0x08` | 4 | Root resource count |
| `0x0C` | 4 | Exact matching `.data` byte length |
| `0x10` | 64 | Eight `(segment_size, alignment)` pairs |
| `0x50` | remainder | 12-byte instruction stream |

The physical segment offsets are cumulative. For the demo's Spider-Man
character archive:

| Segment | Offset | Size | Alignment |
|---:|---:|---:|---:|
| 0 | `0x000000` | `0x0EA000` | `0x10` |
| 1 | `0x0EA000` | `0x110000` | `0x08` |
| 2 | `0x1FA000` | `0x000000` | `0x00` |
| 3 | `0x1FA000` | `0x001568` | `0x04` |

The nonzero sizes sum to `0x1FB568`, exactly matching `spiderman.data`.

## Dictionary instructions

Each instruction is:

```text
u32 opcode
u32 argument
u32 value
```

The opcode clearly contains bit fields. The tool currently exposes:

- high byte: `opcode >> 24`
- tentative resource family: `(opcode >> 8) & 0xFFFF`
- low operation byte: `opcode & 0xFF`

The exact VM semantics remain under investigation. Some instructions can
already be matched to physical resource ranges. In the Tokyo gameworld sample,
for example:

```text
opcode    argument  value
0401B603  003F4970  000004E0
```

corresponds to a resource block beginning at `.data+0x4E0`; that location is
also the archive's first DDS. This is strong evidence that the instruction
stream controls allocation, copying, and/or relocation rather than filename
lookup.

## `hashid.bin`

```text
u32 entry_count
entry[entry_count] {
    u32 resource_hash
    u32 string_offset
}
u8 null_terminated_string_blob[]
```

`string_offset` is relative to the start of the string blob. The demo contains
6,968 entries.

Examples:

| Hash | Resolved name |
|---:|---|
| `0x6F08F6E9` | `spiderman/spider_head` |
| `0x605DF35A` | `spiderman/maskweb_arm` |
| `0x5DEFFC9A` | `spiderman/envmap_eye` |
| `0xD4D1CAEF` | `spiderman/spider_leg` |

## Texture descriptor evidence

The repeatedly observed 0x20-byte descriptor begins with these useful fields:

| Relative offset | Size | Interpretation |
|---:|---:|---|
| `+0x00` | 4 | Hash resolved through `hashid.bin` |
| `+0x04` | 4 | Width in low 16 bits, height in high 16 bits |
| `+0x14` | 4 | DDS offset relative to the local resource-block base |
| `+0x18` | 4 | Exact complete DDS byte length |

Other fields encode mip/format/platform flags and should not yet be rewritten.

## What remains unknown

- complete opcode grammar and relocation behavior
- authoritative resource-family names
- mesh descriptor, vertex declaration, and index-buffer schemas
- skeleton hierarchy and bind-pose representation
- animation track compression
- cross-archive references and all repacking invariants

## PC model group evidence

The dictionary `0x01B0` family describes native model blocks. Confirmed PC
operation meanings are:

| Operation | Current PC interpretation |
|---:|---|
| `0x04` | Array of fixed `0x38`-byte submesh headers |
| `0x05` | `(stream_offset, stream_format)` pointer table |
| `0x06` | Vertex-stream payload |
| `0x07` | 16-bit triangle-strip index payload |
| `0x16` | Material/texture metadata records |

Confirmed submesh header fields include index offset, index count, packed
vertex count/flags, stream-table offset, material hash, and mesh-name hash.

Confirmed stream formats:

| Format | Interpretation |
|---:|---|
| `0x00010C67` | Float32 XYZ positions |
| `0x00020CFE` | Float32 XYZ normals |
| `0x000704D4` | Four packed bone indices per vertex |
| `0x000510B0` | Four Float32 bone weights per vertex |

Weights sum to `1.0` in validated Mysterio and Green Goblin samples. Bone
indices are local to an as-yet-unmapped palette, so they must not be rewritten
as global skeleton indices.

Mysterio's primary model group contains seven named submeshes, 2,561 vertices,
and 3,036 non-degenerate triangle-strip faces. The native OBJ export has finite
coordinates and plausible character bounds.

Until those are proven, replacement should be restricted to equal-length DDS
experiments on copied archives.
