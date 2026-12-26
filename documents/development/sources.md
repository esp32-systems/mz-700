# Sources

| Source | |
| --- | --- |
| The monitors and BASIC 1Z-013B, disassembled | The tape's waves, the notes, the keyboards and what they expect |
| MAME's `mz700.cpp`, `mz80.cpp` and what they use | The memory maps, ports and the PCG-700. Facts only : none of it is used |

`hardware.md` has what they said.

## Code from the owner's other projects

Everything but `mz` is from `sam-coupe`, with small changes. `mz` is new. `mz_run.c`, `mz_video.c` and `mz_sound.c` started from the SAM's.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
