#!/usr/bin/env python3
#
#       The MZ-700's joysticks : BASIC's JOY prints them as they are moved. Run it from anywhere, once build/mz700 is
#       built. It needs S-BASIC, in basic700.mzf in build/roms, or named after it.
#
import os, socket, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.normpath(os.path.join(HERE, "../.."))
sys.path.insert(0, os.path.join(TOP, "source/scripts"))
import control
BASIC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(TOP, "build/roms/sharp-mz700/basic700.mzf")
PROGRAM = '\\n\\n\\n\\n10 A=53248\\n20 FOR I=0 TO 7:POKE A+I,ABS(JOY(I)):NEXT:GOTO 20\\nRUN\\n'    # Onto the top line of the screen
#               Across 1, down 1, across 2, down 2 ; then the buttons, 1 or 2 of each
CASES = (("nothing", 0, 0, (128, 128, 128, 128, 0, 0, 0, 0)), ("left", 1, 0, (0, 128, 128, 128, 0, 0, 0, 0)),
         ("right and up", 2 + 4, 0, (255, 0, 128, 128, 0, 0, 0, 0)), ("the second's down", 0, 8, (128, 128, 128, 255, 0, 0, 0, 0)),
         ("the buttons", 16, 32, (128, 128, 128, 128, 1, 0, 0, 1)))
failed = 0
with tempfile.TemporaryDirectory() as tmp:
    open(os.path.join(tmp, "mz700.cfg"), "w").write("gamepad 5\n")
    with socket.socket() as s: s.bind(("127.0.0.1", 0));port = str(s.getsockname()[1])
    p = subprocess.Popen([os.path.join(TOP, "build/mz700"), "-storage", tmp, "-headless", "-model", "700", "-load", BASIC, "-speed", "8", "-control", port,
                          "-type", PROGRAM], env = dict(os.environ, SDL_VIDEODRIVER = "dummy", SDL_AUDIODRIVER = "dummy"), stdout = subprocess.DEVNULL, stderr = subprocess.DEVNULL)
    try:
        time.sleep(9)
        link = control.Link("tcp:127.0.0.1:" + port)
        for name, first, second, wanted in CASES:
            link.Command("JOYSTICK", "0", "{0:X}".format(first));link.Command("JOYSTICK", "1", "{0:X}".format(second))
            time.sleep(0.8)
            seen = control.ReadMemory(link, 0xD000, 8)
            right = all(abs(a - b) < 4 for a, b in zip(seen[:4], wanted)) and [b != 0 for b in seen[4:]] == [b != 0 for b in wanted[4:]]
            print("{0:<20} : {1} {2}".format(name, "right" if right else "WRONG", list(seen)))
            failed += not right
    finally: p.terminate();p.wait()
sys.exit(1 if failed else 0)
