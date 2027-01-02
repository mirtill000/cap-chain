# Startup and screensaver

Version 0.19.0, requested by the user. Status: compiled and seen in the simulator; to be tried on the device.

## Startup screen

- `common/splash`: a page of the menu, with the same tile, the bar with the name "Capitano" and the real version
  (`PROJECT_VER`) in place of the time. In the tile a ship's wheel turns and stops. Since 0.24.1, in place of the captain of
  0.19.0. It follows Night Mode. While the data is moved from the old partition the bar is in the lower part.
- In the simulator it is shown with `CHAIN_CAPTAIN_SIMU_SPLASH=4` (seconds).

## Aquarium

- `common/screensaver/effects/aquarium.*` (life, without display or sensor, tested by `tests/aquarium_test.cpp`) and
  `aquarium_screensaver.*` (drawing and sensor).
- The water stays level however the device is turned, even upside down. On a table the gyroscope keeps it still while the device
  rotates, then it slowly returns straight.
- Turning fast makes waves; when shaken the five fish flee. A crab walks on the bottom.
- Movement does not close the screensaver: a button does, as before.
- It is the first screensaver. The choice is now in the NVS key `saver`: those who update move to the aquarium once, except
  those who had chosen "Off". The other screensavers are still in Settings, Standby.

Since 0.24.0 it follows the real time, and there is Snow Globe too: `docs/phase-11.md`.

### Fish and light, version 0.23.0

Requested by the user. Compiled and seen in the simulator, to be tried on the device. Screenshots in `docs/ui/aquarium/`.

- `effects/fish_picture.*`: five shapes (clownfish, veiltail, angelfish, tetra, puffer) with fins, light belly, patterns and
  eyes. The fish of Gone Fishing reuse them with their own colors, whiskers, moon and crown.
- `common/gfx/polygon.*` fills polygons with soft edges and fractional positions: M5GFX rounds them to the pixel and the small
  fish trembled. Tested by `tests/polygon_test.cpp`. 32 points at most, because it lives on the stack.
- With any screensaver of the launcher the light goes down little by little, from 30 seconds to 5 minutes without buttons, to
  10%; then the display turns off as chosen in "Screen Off". With "Never" it stays at 10%. A button or an alarm gives back the
  normal light at once. All the light goes through `common/screen_off`: `fade()` and `endFade()`.

### Water, version 0.27.0

Requested by the user. Compiled and seen in the simulator, to be tried on the device. Screenshots `waves`, `splash` and `corner`
in `docs/ui/aquarium/`.

- `effects/water.*`: the surface is the sum of 20 standing waves of the tank, each with the true frequency for its length and the
  depth of the water. They bounce off the glass, die down (the short ones first) and never change the amount of water. The step
  is the exact solution: it stays stable with slow frames too.
- The surface sets itself across everything that pulls, gravity and hand: moving the device the water rises on the opposite side
  and then rocks about every 1.1 seconds. The level changes with the tilt, to always have the same water.
- The current under the surface drags fish, bubbles and weeds, less towards the bottom. Strong waves throw drops, which make
  rings when they fall; so do the bubbles that reach the top and the fish that flee near the surface.
- `effects/water_picture.*` draws the water pixel by pixel, with a soft edge: before, the small waves moved in jerks.
- `tests/aquarium_test.cpp`: constant amount of water, level counted on the pixels at every angle, period, damping, same result
  with short or long steps, glass and bottom that let nothing through, extreme shakes.

Tests on the device: tilt slowly, move sideways and stop, shake, turn flat on a table; see whether the water starts on the right
side, whether it is smooth and whether it calms down in a few seconds.

### Shakes, version 0.28.0

The user reported that the fish disappeared when shaking hard. Measured in the model: they did not leave the screen, but
everything rotated in jerks and each fish jumped by 22-28 pixels per frame on average, up to 93, too much to follow by eye.
Likely cause, to be confirmed on the device. Compiled and seen in the simulator; screenshots `shaken` and `rays`.

- The water stays still while the device turns slowly, but when it is shaken the glass drags it: the jump goes down to about 2
  pixels, never over 16. Continuous rotations are followed as before.
- The fish are carried by the current with some inertia, they lean and straighten up, they swim in pushes and glides. If scared
  they gather in the middle without covering each other; a wave that goes down pushes them down instead of moving them at once.
- Strong waves leave foam under the surface, shakes raise the sand, which then settles, and the crab stops.
- By day three rays of light come down from the side of the sun.

## Menu

Versions 0.21.0 and 0.30.0, requested by the user. Compiled and seen in the simulator, to be tried on the device. Screenshots in
`docs/ui/menu/`.

| Folder | Apps, in order |
|---|---|
| Daily | Weather, Alarm & Timer, Assistant, Lists, Pomodoro, Night Clock, Quick Notes, Voice Memos, QR Codes |
| Control | Remotes, Quick Keys, Universal Remote, BLE Remote, IR Copy, IR Analyzer |
| Lab | Wi-Fi Scan, Wi-Fi Signal, Wi-Fi Channels, Wi-Fi Guard, LAN Devices, LAN Ports, BLE Scan, BLE Finder, BLE Trackers, Beacon Reader |
| Tools | Light, Stopwatch, Bubble Level, Motion Guard, Tuner, Sound Maker, Spectrum, Noise |
| Games | Motion, Flying, Classics, Pet, Daily Challenge, Trophies |
| Games, Motion | Tiny Planet, Deep Dive, Black Hole, Gone Fishing, Moon Lander, Ski Slalom, Meteor Field, Safe Cracker, Gyro Pong, Lighthouse, Tea Time, Marble Maze |
| Games, Flying | Flight School, Paper Pilot, Sky Glider, Mail Plane, Final Approach |
| Games, Classics | Snake, Bricks, 2048, Sequence, Reflex, Dice, Your Turn |
| Games, Two Players | Duel, Sea Battle, Liar's Dice, Ring Pong, Sumo, Tug of Worlds, Safe Heist, Defuse, Spy Code, Blind Pilot, Pet Visit: with another device (`docs/two-player-games.md`) |
| Settings | Update, Motion Test and I2C Scan are opened from here and come back here |

- 0.42.2: Quick Notes is in Daily, no longer alone in front of the menu, at the request of the user. The menu begins with Favorites. Notes, reminders,
  favorites, tiles and held buttons stay as they were: apps are found by name.
- 0.41.0: Deep Dive in Motion, now with 11 items; Blind Pilot, Liar's Dice and Tug of Worlds in Two Players, in the same order as on the StopWatch.
- 0.44.0: Black Hole in Motion, now with 12 items, and Spy Code in Two Players, now with 11.
- 0.40.0: Sand Art and Beat Tap removed at the request of the user. A favorite, a tile or a held button that names a removed app is
  skipped, without errors; the saved choice is not changed.
- 0.40.0: the menu asks the network for the time at startup and then once a day: `docs/reliability.md`, Clock.
- 0.30.0: no list has more than 10 items (Games had 25). From the dashboard, with the folders never opened before, an app takes
  8.2 presses on average instead of 9.8, and 12 at most instead of 17; the count is made on the lists, it is not a measurement
  of use. IR Copy, Daily Challenge, 2048, Dice and Pet take two presses more.
- **OK held on an app** adds it to Favorites, or removes it. In Favorites a removed app stays until the folder is left, so doing
  it again puts it back. Not for folders and Settings. The page in Settings remains.
- Settings: Dashboard, Favorites and Shortcuts in Home & Buttons. Reorganized in 0.37.0: `docs/settings.md`.
- Names: Bubble Level (was IMU Bubble Level), Pomodoro (Pomodoro Timer), BLE Remote (Remote), Universal Remote (Universal), QR
  Codes (QR). `app_launcher/shortcut.cpp` recognizes the old names in the saved choice of the dashboard: whoever renames an app
  should add a line. The names of the games must not change: medals, challenges and lessons use them.
- Each folder opens again where it was left, until the device is powered off.
- The dots are 13 at most and scroll: with 24 games they went off the screen. A smaller one tells that there is more. Since 0.30.0 only Favorites can need it.

## Tests on the device

| What to do | Expected result |
|---|---|
| Turn on | a wheel that turns and stops, the installed version, then the dashboard |
| Wait 30 seconds on the dashboard | the aquarium starts; sharp fish, smooth movement |
| Wait 5 minutes | the light goes down without visible steps; a button gives it back at once |
| Tilt and turn upside down | the water stays level, on the right side |
| Turn it on a table, then shake it | the water stays behind; waves and fish that flee |
| Repeat with the display rotated in Settings | as above |
| Games: leave halfway and come back | it opens on the same game; the dots stay on the screen |
| Press a button | the dashboard returns, without opening anything |
| Hold OK on an app, then on another one, and open Favorites | both are there; a short press still opens the app |
| Games, Motion, a game, then the red button three times | Motion, Games, then the menu |
| Settings, Update, then the red button | back in Settings |
