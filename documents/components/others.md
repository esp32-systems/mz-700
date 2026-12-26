# The rest

- `z80` : the Z80, and its debugger. From `sam-coupe`, where it was checked.
- `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `roms`, `common` and `control` : the same. `source/runtime` is what stands in for the board on the PC, with SDL3.
- `source/mz700/main.c` has the options and the main loop, `input.c` the special keys, gamepads and starting a tape, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
