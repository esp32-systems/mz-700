# components/mz : the computers

`mz_machine.c` has the memory, the 8255, the MZ-700's banks and the frame. The Z80 is built in it. What differs between the four is in its table `timings`, and in a few tests of `model`.

A 4K page is read through a pointer. The devices' page has none, and `_ReadDevice` does it. `_Wait` is called before anything is used, for two things : the MZ-700's wait for the characters' memory, and **to keep the time for the devices**, which the Z80 does by itself only for ports. Without that, waves that were saved were wrong by a line.

`mz_run.c` keeps it in time. While a tape's motor turns it goes as fast as it can.

## The picture : `mz_video.c`

Each line's characters are looked up as it begins, and go in a queue to core 1, which makes them pixels, 3 x 3.

## The timer and sound : `mz_timer.c`, `mz_sound.c`

The 8253's counters are worked out from the time when something asks. Counter 0's output is the sound. Its changes go in a queue to core 1.

## The keyboards : `mz_keyboard.c`

There are four. `plain` and `shifted` have what is on each key, as each monitor's own table says, and `named` the others. A character of the PC's is looked up in them.

SHIFT goes down or up a frame before the key : a monitor reads its rows one after another, and can miss it if they change together.

## Tapes : `mz_tape.c`

- **Fast** : the monitor's four routines are changed in its ROM to do a block at once (`MCHPatchROM`). BASICs for the MZ-700 have their own, which are found and changed as they are loaded (`MCHPatchProgram`).
- **Real**, or a program with its own routines : waves, both ways.
- When a tape ends, `_FindMore` looks for the game's next file, one whose name is the same up to the bracket.

`TAPMode` : programs set the 8255's mode and then its bit C3, which isn't to start the motor. BASIC doesn't start otherwise.
