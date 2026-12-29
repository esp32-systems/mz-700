# The ROMs

They aren't included, as they are copyright.

**Put them in `/systems/roms/sharp-mz700` on the SD card.** On a PC that is `roms/sharp-mz700`, in the directory that the program is in, or `build/roms/sharp-mz700` if you built it yourself.

You need the two for one computer. Without the MZ-700's, it is the first one that you have.

| File | Size | | SHA-256 |
| --- | --- | --- | --- |
| `mz700.rom` | 4096 | MZ-700, 1Z-013A | `ae1d65717414d4693158cbbd9ab707aa43e4e1ac0b2ae0e13ee3f68c66cba81b` |
| `mz700-font.rom` | 4096 | Its characters | `cbaead270b91b69dca085e323afd726f84662de8a00cdb38498b8d9c0ac19dcc` |
| `mz700j.rom` | 4096 | Japanese MZ-700, 1Z-009B | `46995e1fa686c7b9fb00d8ef07293769fa87829aa5f9e0493e713dfa223304c8` |
| `mz700j-font.rom` | 4096 | Its characters | `77148bcc9515cee2ab5e1e70461ca67ccf8798c3fa44edeff9f62e490111b093` |
| `mz80k.rom` | 4096 | MZ-80K, SP-1002 | `d95ef13a6283140598c1afabe4a59f0f9c52e6dab15cc5b6ef6befc3fad98cc0` |
| `mz80k-font.rom` | 2048 | Its characters | `0245e465ada7f4787ba1a73d5368965585f19e9e0ced346f7d957b0b784489f8` |
| `mz80a.rom` | 4096 | MZ-80A, SA-1510 | `bd601a6f0ff9f6bf2d930b3ce5a2fbe3fd6c9974ff62f7946c38f70c47401cd5` |
| `mz80a-font.rom` | 2048 | Its characters | `c14845b542518122c18c8fdb6cb5338c71ba7a846ef3b80f1ae92a1f28bac868` |

They can be read from the chips of a real one. `sha256sum <file>` shows if one is the same. The characters may have either end of each byte on the left : it works out which.

## BASIC

It was a tape, and is needed for games in BASIC. Put it with the ROMs, with these names :

| File | For | |
| --- | --- | --- |
| `basic700.mzf` | The MZ-700 | 1Z-013B |
| `basic700j.mzf` | The Japanese MZ-700 | Its own is Hu-BASIC or S-BASIC |
| `basic80k.mzf` | The MZ-80K | SP-5025 |
| `basic80a.mzf` | The MZ-80A | SA-5510 |
