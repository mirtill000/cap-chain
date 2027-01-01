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
