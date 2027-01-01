# Speed 0.42.0

Requested by the user: single slow pictures are noticed while playing, and some games are slow throughout.
Status: compiled and seen in the simulator, **not tried on the device**. The simulator knows neither the display, nor the buses, nor the memories.

## Reported by the user, 0.41.0

| Game | Frames per second | Slowest picture |
|---|---|---|
| Liar's Dice | 41 | 104 ms |
| Blind Pilot | 39 | 169 ms |
| Tug of Worlds | 35 | 118 ms |
| Ring Pong | 32 | 112 ms |

The five games reported before them (Marble Maze, Mail Plane, Paper Pilot, Final Approach, Sky Glider: `docs/motion-games.md`) have the same numbers
in the repository of the StopWatch. They may come from that device: the user has to tell.

## What changed

| Item | Before | Now |
|---|---|---|
| Display | 115200 bytes at 80 MHz are 11.5 ms for each picture, and the game waited for them | the picture is copied to the PSRAM and sent by a task on the other core, while the next one is made. `PictureSender` in `hal_display.cpp`; without memory for it, as before |
| Light | six messages on the I2C bus each time, and the library waits 50 ms before it repeats a lost one | three, without a pause: what is lost is sent again by the main loop, 20 ms later |
| Power source, every 3 seconds in every game | the same 50 ms | one short reading; if it is lost twice the last value stays, for three times in a row |
| Edges of circles, round rectangles and lines | five functions of the library for each pixel | `gfx::fillSmoothCircle()` and the others of `common/gfx/smooth_shapes`, from the StopWatch, in all the games |
| Beam of Lighthouse | `fillArc` tries every pixel of the half circle | `gfx::Sector`, from the StopWatch, with the same pixels |
| Sky, haze and ground of the flying games | one over the other | each pixel once |
| Program | read from the flash | `CONFIG_SPIRAM_XIP_FROM_PSRAM`: copied to the PSRAM at startup. Tried by the user on the StopWatch |

The rules of the games and the messages between two devices are the same.

That a lost message is the cause of the slow pictures is likely, **not proved**. So Check-up now tells it.

## Check-up

Two items for each of the last five games:

- "Tug of Worlds: 35", "Draw 12, send 3 of 28": milliseconds of an average picture. What is left is moves, sensor, radio and sound.
  "Send" is the copy, and the wait for the picture before when the game is faster than the display.
- "Slowest 118 ms", "Mostly light, 100 ms": what took longest in the slowest picture: moves, drawing, sending, light, power chip, clock
  (alarms, and once a minute the timer of the power chip), sensor, radio.

`frame_log::Timed` gives the time of a block to a part.

## Checks

- 30000 random shapes compared with the library, inside the screen: circles, round rectangles and lines as wide at both ends are the same, at
  most one level of color apart, in about a third of the time on the computer. In 227 lines with different ends a few pixels changed, that the
  library missed. For lines partly out of the screen the library misses some pixels too, and it forgets the clip rectangle.
- `tests/sector_test.cpp`, `tests/frame_log_test.cpp`. 21 games opened in the simulator with
  AddressSanitizer, and Tug of Worlds between two: no error.
- QEMU, without the chips of the board: the program is copied to the PSRAM and arrives at `app_main()`. There the floating point unit is off at the
  start, and a constant of `water.cpp` computed before `app_main()` stops it: turned on with the debugger. On the device it has always worked.
- Screenshot of Check-up: `docs/ui/reliability/checkup-slowest.png` (the milliseconds are those of a computer).

## What it costs

- PSRAM: about 2.9 MB for the program and 113 KB for the copy of the picture. Internal memory: 7.5 KB for the two parts, 3 KB for the task.
- The startup is longer by the time of the copy of the program.
- More pictures a second also mean more work: the consumption during a game is to be measured.

## For those who update

`sdkconfig.defaults` has changed: delete `.pio` and `sdkconfig.capitano` (`build` and `sdkconfig` with idf.py). An `#error` is a reminder. Same
partitions, same data.

## To try on the device

| # | Test | If it fails |
|---|---|---|
| 1 | It starts; menu and dashboard without lines, wrong colors or pieces of two pictures | `PictureSender` |
| 2 | The same games as before, then Check-up: both items of each one | the part that it names |
| 3 | The display off and on again, also after five minutes in the dark; the picture turned | `PictureSender::wait()` |
| 4 | LED Test and Light: each color, then off | `sendColor()` in `hal_rgb.cpp` |
| 5 | USB cable in and out: the battery icon follows | `refreshPowerSource()` |
| 6 | Wi-Fi Scan, BLE Scan, a Voice Memo of five minutes | memory: Check-up, Memory |

## Tug of Worlds, version 0.42.1

Reported by the user on 2027-01-01, version of the firmware not told: Sea Battle 51 (slowest 102 ms), Liar's Dice 42 (109), Tug of Worlds
35 (114), Blind Pilot 31 (173). "The more worlds I eat, the more I grow and the slower the game becomes."

Cause, found by counting cycles in QEMU with the real sources: a larger planet is seen from farther away, and the red border of the space
comes on the screen. Each of its pixels needed a hypotenuse, a mix of two colors and a call of the library. In thousands of cycles of the
emulator, that are good only to compare:

| Radius of the planet | Background before | Background now | Whole picture before | Whole picture now |
|---|---|---|---|---|
| 12, at the start | 52 | 15 | 96 | 59 |
| 30 | 52 | 16 | 99 | 64 |
| 45 | 75 | 18 | 129 | 72 |
| 60 | 197 | 28 | 250 | 81 |
| 80 | 120 | 20 | 167 | 66 |

`gfx::fillDiscGround()` writes each pixel once, without square roots at the border. Compared with the exact formula on 2400 pictures: never more
than one level of color apart. The rules and the messages are the same.

Status: compiled and seen in the simulator, not tried on the device. To try: a whole bout, growing as much as possible, then Check-up. The speed
should no longer fall with the size.

## The whole firmware, version 0.43.0

Requested by the user: what was done for some apps, in all of them where possible. Each app was opened in the simulator, and its pictures counted.

| Item | Before | Now |
|---|---|---|
| Edges of circles, round rectangles and lines | the fast functions only in the games | everywhere: menu, dashboard, settings, aquarium, lists, and the apps of the original firmware. About 280 calls |
| Parts of rings (Gyro Pong, Ring Pong, Lighthouse, Safe Cracker, protractor...) | the library tries each pixel | `gfx::fillArc()`, about a third of the time |
| Transparency (toasts, page changes, turned text and masks) | the library | `gfx::fillRectAlpha()`, about half of the time |
| Red button, read every 10 ms in every app and game | a lost message stopped everything for 50 ms | one short message; the last state stays until the next one |
| Battery and charge, every second in the apps with the bar at the top | the same 50 ms | the same as above |
| Lists with a search going on (Wi-Fi Scan, Wi-Fi Guard, BLE Scan, BLE Finder, BLE Trackers, Beacon Reader, BLE Remote), their details, Assistant, Remotes while it listens | the same picture drawn again without a pause | 30 times a second. The processor has time for the radio, and the battery lasts longer |

The pictures are the same: 40000 random arcs compared with the library (one pixel in 86 million), 30000 other shapes in two formats (transparency
identical). One correction: the leaf of the berry in Pet had a wrong color, it is green.

Left as they are: ellipses and `gfx::Sector` (already fast), text, the pages of Bubble Level and Motion Test (a picture at each turn of the loop is
what they are for), and the slow functions of the libraries where nobody waits: startup, standby, turning the power of a part on or off.

Status: compiled, seen in the simulator with AddressSanitizer, **not tried on the device**. To try: the red button in the apps, in a game, with the
display off (one press and two, Pocket Lock too), and after five minutes in the dark; the battery and the charge in the bar, with the cable in and out;
BLE Finder, that should follow as before; Check-up after Ring Pong and Gyro Pong.
