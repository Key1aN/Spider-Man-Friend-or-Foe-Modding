# Canonical game build identity

All absolute addresses, byte patches and runtime hooks in this repository are
scoped to one executable family. A matching filename is not sufficient; verify
the SHA-256 hash.

## Retail analysis target

| Field | Observed value |
|---|---|
| Platform | Windows PC |
| SKU / region | `NA` / North America (`ini/sku.ini`) |
| Configured language | English (`ini/sample_user.ini`) |
| PE language resource | English (United States) |
| Original filename | `Game.exe` |
| Product name | `Spider-Man(TM): Friend Or Foe Game` |
| Company | `Activision Inc.` |
| File version | `1, 0, 0, 111` |
| Product version | `1, 0, 0, 0` |
| File size | `2,320,896` bytes |
| Machine | x86 / `IMAGE_FILE_MACHINE_I386` (`0x014C`) |
| Optional-header magic | PE32 (`0x010B`) |
| Preferred image base | `0x00400000` |
| Linker timestamp | `2007-08-29T23:23:44Z` |
| SHA-256 | `E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A` |
| SHA-1 | `8C91DA34FC24829122C31715291A044C179B6585` |

The SKU value is stronger region evidence than the PE language resource: the
resource establishes English (United States), while `SKU=NA` explicitly names
the North American build configuration. The installation also carries English
and UK-English front-end localization files; that does not change the active
SKU recorded above.

## Known derivatives

These hashes identify locally built derivatives; none of the binaries are
distributed by this repository.

| Derivative | Purpose | SHA-256 |
|---|---|---|
| Skip Startup V8 | User-selected clean intro skip | `1A492E77238DD8B486C0E8BEFE91CBCFD2BD80E15C053772C4520D1C56FB9A3A` |
| Skip Startup V10 | Current runtime-menu development target | `4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6` |
| Debug Start V11 | Experimental Debug Start route | `F652E3534D958F91D52F0F5D0E421F39CFCC85EB859C22B39FED4558A149D11E` |

The current working installation observed during repository preparation had
`Game.exe` equal to the V10 hash. The untouched retail executable was preserved
separately and matched the canonical retail hash. This repository keeps only
the builders and hashes, not either executable.

## Verification

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath "D:\Games\Spider-Man - Friend or Foe\Game.exe"
```

If the result is unknown, do not apply an executable patch or use hard-coded
addresses. First identify the build and port the guards using static evidence
plus a fresh runtime acceptance pass.
