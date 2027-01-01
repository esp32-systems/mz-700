# Using it

It is a Sharp MZ-700, a Japanese MZ-700, an MZ-80K (or MZ-80C, which is the same) or an MZ-80A : a Z80, 40 x 25 characters, one voice and tapes. The menu says which.

## On a PC

```
make -C source/mz700 emulator
build/mz700 -start /game.mzf
```

It needs a C compiler, CMake and SDL3. `build/mz700 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | A tape on the storage : start its first program |
| `-load <file>` | The same, from anywhere on the PC |
| `-tape <file>` | A tape, but don't start it |
| `-model <name>` | `700`, `700j`, `80k` or `80a` |
| `-characters <kind>` | `own`, `european` or `japanese` : those that an MZ-700 shows |
| `-pcg` | With a PCG-700 |
| `-slow` | Tapes take as long as real ones |
| `-turbo` | The Z80 as fast as there is time for |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type this once it is ready. `\n` is CR |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run for so long, then save the picture, or the memory |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Starting a game

Ctrl-F11 opens the menu. "Start a file" takes a `.mzf`, `.mzt` or `.m12`.

- **Choose the right computer first**, and "Restart". Many MZ-80K games work on an MZ-700, but not all.
- **A game in BASIC** needs BASIC, which goes in first if it is there : `roms.md`.
- **A game in several files** goes on to the next by itself, if they are in one directory and their names are the same up to the first bracket, as `Name (Loader).mzf` and `Name (Program).mzf`.
- **Japanese games** need the Japanese characters, or their pictures are wrong : Space Harrier is full of arrows without. Change "Characters" in the menu, and see at once. A few need the whole Japanese MZ-700.

By hand : choose "Tape", and type `L` (MZ-700, MZ-80A) or `LOAD` (MZ-80K) in the monitor, and CR. In BASIC it is `LOAD`, then `RUN`.

## The emulator's own keys

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## The MZ's keys

Letters, numbers and signs give what is on your own keyboard. These are different :

| PC | MZ | PC | MZ |
| --- | --- | --- | --- |
| Escape | BREAK | Tab | GRAPH |
| Home | HOME or CLR | Caps Lock | ALPHA, or SML/CAP |
| Backspace, Delete | DEL | Insert | INST |
| F1 to F5 | The MZ-700's | Ctrl | CTRL |

**A gamepad** is keys, as few games know of joysticks. "Pad" in the menu says which :

| | Left, right, up, down | Buttons |
| --- | --- | --- |
| Cursor keys | The cursor keys | Space, CR |
| 4 6 8 2 | Those | Space, 5 |
| A D W S, Z X Q A, Z / Q A | Those | Space, CR |
| MZ-700 joysticks | No keys : the MZ-700's own joysticks, with both gamepads | Their two buttons |

The joysticks are the MZ-1X03. In S-BASIC, `JOY(0)` and `JOY(1)` are how far across and down the first is, 0 to 255, and `JOY(2)` and `JOY(3)` the second. `JOY(4)` to `JOY(7)` are their buttons, -1 if pressed.

## The menu

Arrow keys move and change, and RETURN chooses. What you choose is kept in `mz700.cfg`, which is in `/software/sharp-mz700` on the board.

- **Characters** : the model's own, or the European or Japanese ones. Only the two MZ-700s can change them. Each needs its ROM.
- **PCG-700** is an extra that lets a program draw its own characters. A few games want one.
- **Rewind it** shows how far the tape has got.
- **Tapes load** : "Fast" is at once. "Real" is as slow as one, and may help a game that won't load.
- **Z80** : "Turbo" gives it all the time that there is.

## Saving

Saving adds to the end of the tape's file. Make an empty file, whose name ends in `.mzf`, for a new one.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
