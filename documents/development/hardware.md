# The hardware

From the monitors' ROMs, which were disassembled, and MAME's sources.

## The computers

| | MZ-700 | Japanese | MZ-80K, MZ-80C | MZ-80A |
| --- | --- | --- | --- | --- |
| The Z80 | 3,546,894Hz | 3,579,545Hz | 2MHz | 2MHz |
| A line | 227.2 T-states | 228 | 128 | 128 |
| Lines | 312 | 262 | 260 | 260 |
| The sound's clock | 1,108,404Hz | 894,886Hz | 1MHz | 1MHz |
| Counter 1's clock | A line | A line | 31,250Hz | 31,250Hz |

The sound's clocks are from the table of notes in each ROM, whose A is then 880Hz. MAME has another for the PAL one, and its A isn't.

The picture is 40 x 25 characters of 8 x 8, in the first 200 lines, and the first 128 T-states of each (80 at 2MHz).

## Memory

| | |
| --- | --- |
| `0000` | The monitor, 4K |
| `1000` | RAM, to `CFFF`. The MZ-80K may have less |
| `D000` | The characters. 2K, or 1K on the MZ-80K |
| `D800` | The MZ-700's colours : bits 0 to 2 the paper, 4 to 6 the ink (blue, red, green), and 7 the second set of characters |
| `E000` | The 8255, to `E003` |
| `E004` | The 8253, to `E007` |
| `E008` | Written, bit 0 lets counter 0 go : the sound. Read, bit 0 changes 69 times a second, and bit 7 is the horizontal blank. Bits 1 to 4 are the joysticks : the first across and down, then the second. In the picture they are buttons, 0 if pressed. When the vertical blank begins they go low, for 300 T-states and 28 more for each of 0 to 255 (from S-BASIC's `JOY`) |
| `F000` | A disk's ROM |

**The MZ-700's banks**, by writing anything to a port :

| Port | |
| --- | --- |
| `E0` | RAM at `0000` |
| `E1` | RAM at `D000` to `FFFF` |
| `E2` `E3` | Undo them |
| `E4` | Undo all |
| `E5` `E6` | Nothing at `D000` to `FFFF`, and undo that |

**The MZ-80A** : reading `E00C` swaps `0000` and `C000`, and `E010` swaps them back. Reading `E200` to `E2FF` scrolls the screen, by 8 characters each, and `E014` and `E015` are normal and reversed.

**The PCG-700** : `E010` is the data, `E011` the address, and `E012` the address's bits 8 and 9, and bit 2 the set. A rise of bit 4 writes it, bit 5 copies the ROM's instead, and bit 3 turns them off. It is for characters `80` to `FF` of each set.

## The 8255

| | |
| --- | --- |
| A | 0 to 3 : the keyboard's row. 7 : lets the cursor's timer go |
| B | The keys, 0 if down |
| C, out | 1 : the tape's data. 2 : lets the timer interrupt (MZ-700). 3 : each rise starts or stops the motor |
| C, in | 4 : the motor is on. 5 : the tape's data. 6 : the cursor. 7 : 0 in the vertical blank |

## The 8253

Counter 0 is the sound. Counter 1 divides its clock for counter 2, which interrupts : the clock, `TI$`.

## Tapes

`.mzf` is a header of 128 bytes, then the program. `.mzt` and `.m12` may have several.

| | |
| --- | --- |
| `00` | 1 machine code, 2 or 5 BASIC, 3 and 4 data |
| `01` | The name, which ends with `0D` |
| `12` `14` `16` | The size, where it goes, and where it starts |

On the tape a 0 is high for 240us and low for 264, and a 1 is 464 and 494. A byte is a 1 and then its bits, from the top. A header and a program are each : many 0s, a mark (40 1s and 40 0s, or 20 and 20 for a program), a 1, the bytes, how many 1s they had in 16 bits, a 1, 256 0s, the bytes again, a 1.
