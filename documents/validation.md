# What was tried

On the PC, 26th December 2026, unless it says otherwise. Nobody has listened to it.

## The tests

`python3 source/tests/mz/run.py`, on all four computers. None is wrong.

- The banks, every pixel of a picture, how often the timer interrupts, and the sound's pitch (within 0.4%).
- Tapes : saved at once and as waves, which are the same, and loaded both ways.
- Every letter, number and sign that is typed.

## Programs

From a collection, each was started by a script, which looked at the screen after 50 seconds.

| | Tried | Run | |
| --- | --- | --- | --- |
| MZ-700 | 653 | 630 | |
| MZ-80K | 418 | 385 | |
| MZ-80A | 282 | 281 | |

"Run" is that something is on the screen, not that it was played. Most of the rest are the data of another, for a Japanese or other BASIC, for an MZ-800, or wait for a key with nothing on the screen.

Pictures of about 150 were looked at. Some that work : Space Harrier, Mappy, Zeplis, Super Puck-Man, Star Avenger, Circus Star, Eugea, Frogger, Pak-Man, Nudger, Cosmiad and Club Golf.

## On the board

At full speed : 50 frames a second, or 60 for all but the European MZ-700.

| | Core 0 |
| --- | --- |
| The monitor | 12% |
| Space Harrier | 15% |
| Club Golf, in BASIC | 12% |
| An MZ-80K or MZ-80A game | 10% |

## The joysticks

`python3 source/tests/joystick.py`, on the PC, 26th December 2026 : right. S-BASIC's `JOY` gives 0, 128 and 255 for both joysticks in both directions, and each button. Of the 832 MZ-700 programs here only Super Helicopter seems to read them, besides those in BASIC. It hasn't been played with them.
