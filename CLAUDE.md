# Capitano

Extension of the original firmware of the M5Stack Chain Captain (C160), with the same graphics.
This file has rules, features, phases and progress: **if a session is interrupted, start again from here**.
Speak Italian with the user. Everything in the repository is in English: UI texts, code, comments, documents and this file.

## Base

- Upstream: <https://github.com/m5stack/M5Chain-Captain-UserDemo> (MIT, V0.2, commit `50260e6`), remote `upstream`.
- Local working branch: `capitano`.
- Stack: ESP-IDF v5.5.5, C++, LVGL 9.5.0, M5GFX 0.2.28, Mooncake 2.3.3, smooth_ui_toolkit 2.14.0 (versions in `repos.json`).
- Hardware: ESP32-S3, 16 MB flash, 8 MB PSRAM, 240x240 LCD without touch, 3 buttons plus the red button, IMU, RTC,
  IR TX/RX, microphone, speaker, 800 mAh.
- To read before writing code: `README.md`, `simu/README.md`, `main/assets/README.md`, `main/main.cpp`,
  `main/hal/hal.h` and the existing apps.

## Progress

States: `to do`, `in progress`, `compiled`, `seen in the simulator`, `tried on the device`. Never mix them up.

| Phase | Content | Status | Notes |
|---|---|---|---|
| 0 | Original simulator | seen in the simulator | 8 screens in `docs/ui/original/` |
| 0 | Original firmware | compiled | 2476912 bytes, `dependencies.lock` unchanged |
| 0 | 16 MB backup and `docs/restore.md` | tried on the device | `Backup OK` reported by the user; SHA-256 not given; restore not tried |
| 0 | Flash of V0.2 and guided check | tried on the device | "It all works" reported by the user |
| 1 | Folders in the launcher + Dice | tried on the device | `docs/ui/phase1/`; "It all works" reported by the user |
| 2 | 16 MB partitions + signed OTA with rollback | tried on the device | "It all works" reported by the user, without details: update from a release, "Go back" and minimum heap not confirmed; QEMU tests in `docs/update.md` |
| 3 | Extended IR Copy and macros | tried on the device | Remotes app in Lab, `docs/remotes.md`; "0.4.0 installed and working" reported by the user, without details on the two appliances |
| 4 | Wi-Fi Scan, BLE Scan | compiled and seen in the simulator | `docs/phases-4-6.md`, `docs/ui/phase4/`; to try: 20 alternating openings, heap from the log |
| 5 | Game engine, Snake, Marble Maze, Reflex | compiled and seen in the simulator | `docs/ui/phase5/`; to try: 30 fps from the log, tilt direction |
| 6 | Weather, QR | compiled and seen in the simulator | `docs/ui/phase6/`; to try with the real network |
| 7 | B features, without Home and Tools (request of the user) | compiled and seen in the simulator | `docs/phase-7.md`, `docs/ui/phase7/`; tests to do in the "Device" column |
| 8 | C features: LAN Ports, IR Analyzer, Noise, I2C Scan, Pet | compiled and seen in the simulator | `docs/phase-8.md`, `docs/ui/phase8/`; tests to do in the "Device" column |
| D | Dashboard as the first screen, Chain IoT hidden, then removed (requests of the user) | compiled and seen in the simulator | `docs/phase-8.md`, `docs/ui/dashboard/` |
| M | Twelve games with the motion sensor | shared modules and Motion Test tried on the device ("works very well", without measurements); 1 Safe Cracker tried ("works well", without fps); 2 Gyro Pong, 3 Lighthouse, 4 Tea Time tried ("All ok. Perfect", without fps); 5 Sand Art, 6 Tiny Planet, 7 Gone Fishing, 8 Moon Lander, 9 Final Approach, 10 Paper Pilot, 11 Sky Glider, 12 Mail Plane compiled and seen in the simulator | rules, status of each game and stops in `docs/motion-games.md`, `docs/ui/motion/` |
| W | Add network and Saved networks in Settings; connecting from Wi-Fi Scan (0.30.1) | compiled and seen in the simulator | `docs/wifi-networks.md`, `docs/ui/networks/`; real connection to try |
| 9 | Improvements 0.12.0: display that turns off in the apps, dashboard of choice, weather from the dashboard, Alarm & Timer, 2048 resumed, new ones in LAN Devices, `tools/release.py` | compiled and seen in the simulator; 0.12.0 installed by the user, tests without details | `docs/phase-9.md`, `docs/ui/phase9/`; the user publishes the release |
| U | Universal (universal remote) in Lab | compiled and seen in the simulator | `docs/universal.md`, `docs/ui/universal/`; the GPL database is downloaded, never in the repository |
| O | Optimization 0.16.0: firmware from 73.0% to 44.6% of the partition | compiled and seen in the simulator | `docs/optimization.md`; to try on the device |
| S | "Capitano" startup (since 0.24.1 a ship's wheel in the menu tile, without the captain), Aquarium screensaver, IR Copy in Tools (0.19.0) | compiled and seen in the simulator | `docs/system.md`, `docs/ui/system/` |
| 10 | Twelve improvements 0.20.0: Stopwatch, Light, Tuner, Spectrum, protractor, Night Clock, Trophies, Daily Challenge, Flight School, Beat Tap, looks of Tiny Planet, caught fish in Aquarium | compiled and seen in the simulator | `docs/phase-10.md`, `docs/ui/phase10/` |
| V | Menu items (0.21.0): order in the folders, clearer names, position remembered, dots that scroll | compiled and seen in the simulator | `docs/system.md`, `docs/ui/menu/` |
| R | Reliable alarm (0.22.0): turning on from off, "Missed alarm", saving on leaving, minimum volume, display off in the launcher too | tried on the device: "Ok, the alarm works" reported by the user, without details | `docs/alarm.md`, `docs/ui/alarm/` |
| L | Fish of the aquarium drawn again and light that goes down during the screensaver (0.23.0) | compiled and seen in the simulator | `docs/system.md`, `docs/ui/aquarium/` |
| E | Twelve improvements 0.24.0: gentle alarm and alarm to shake, reminders on notes, Beacon Reader, Motion Guard, Ski Slalom, Power Save, dashboard with six tiles, Favorites, Night Mode, Aquarium with the real time, Snow Globe | compiled and seen in the simulator | `docs/phase-11.md`, `docs/ui/phase11/` |
| A | Lists and Assistant with Gemini (0.25.0): shopping, things to do, notes, spoken questions, reminders with a text | compiled and seen in the simulator, never with a real key | `docs/ai-assistant.md`, `docs/ui/phase12/` |
| P | LAN Ports with fingerprint of services and device, new Assistant icon (0.26.0) | compiled and seen in the simulator | `docs/lan-ports.md`, `docs/ui/lan-ports/` |
| Q | Aquarium water with real waves, splashes and current; Pet that feels movement (0.27.0) | compiled and seen in the simulator | `docs/system.md`, `docs/phase-8.md`, `docs/ui/aquarium/`, `docs/ui/pet/` |
| B | Fixes 1-6, consumption (slow loop, motion sensor off, labels in flash) and an aquarium that can be shaken (0.28.0) | compiled and seen in the simulator | `docs/review-0.28.0.md`, `docs/system.md`, `docs/ui/aquarium/` |
| K | Shortcuts (0.29.0): holding PREV, OK or NEXT opens Voice Memos, Assistant, Light, in standby too; Settings, Shortcuts | compiled and seen in the simulator | `docs/shortcuts.md`, `docs/ui/shortcuts/` |
| F | Menu (0.30.0): Control folder, Games with Motion, Flying and Classics inside, Update and hardware tests in Settings, OK held for Favorites | compiled and seen in the simulator | `docs/system.md`, `docs/ui/menu/`; proposals for 1.0 in `docs/version-1.0.md` |
| B2 | Battery (0.31.0, green LED off in standby in 0.31.1, deep rest and half light in 0.32.0): the panel sleeps, longer sleep of the processor, 240/80 MHz, amplifier off in silence, forgotten radios closed, Power Off, page Battery in Settings | compiled and seen in the simulator, no current measured | `docs/battery.md`, `docs/ui/battery/` |
| T | Reliability (0.33.0): time from the network, cities with daylight saving time, long texts out of the settings memory, Check-up in Settings | compiled and seen in the simulator | `docs/reliability.md`, `docs/ui/reliability/` |
| N | Timers with a name, Your Turn (coin, draw, teams, turn clock), all the LEDs off in standby (0.34.0) | compiled and seen in the simulator, LEDs only compiled | `docs/timers-and-turns.md`, `docs/ui/turns/` |
| X | Known infrared protocols sent clean, Quick Keys, Meteor Field (0.35.0) | compiled and seen in the simulator | `docs/quick-keys-and-meteors.md`, `docs/ui/quick-keys/` |
| G | Sound Maker (0.36.0): tones, ultrasound up to 22 kHz, noises and sounds to sleep | compiled and seen in the simulator, never heard on the device | `docs/sound-maker.md`, `docs/ui/sound-maker/` |
| P2 | Pocket Lock (0.36.1): two presses to leave the screensaver and the standby | compiled and seen in the simulator | `docs/pocket-lock.md`, `docs/ui/pocket-lock/` |
| Z | Settings reorganized, with values, and Sync Now for the clock (0.37.0) | compiled and seen in the simulator | `docs/settings.md`, `docs/ui/settings/` |
| W2P | Games for two devices (0.38.0): Duel, Sea Battle, Ring Pong, Safe Heist, Pet Visit, with ESP-NOW; question before leaving (0.38.1); Sumo and Defuse (0.39.0) | 0.38.0 tried on the two devices: "it all works very well", Ring Pong slightly slow; 0.38.1 and 0.39.0 compiled and seen between two simulators | `docs/two-player-games.md`, `docs/ui/two-players/` |
| J | Sand Art and Beat Tap removed (0.40.0) | compiled and seen in the simulator | `docs/system.md`; order of the daily challenges changed, `docs/phase-10.md` |
| C | Time asked to the network at startup and once a day; second supply of the clock chip (0.40.0) | the first compiled and seen in the simulator, the second only compiled | `docs/reliability.md`: tests to do with the device off, on battery |
| S4 | Four games of the StopWatch (0.41.0): Deep Dive alone; Blind Pilot, Liar's Dice, Tug of Worlds for two | compiled and seen in the simulator, between two Captains and between a Captain and a StopWatch in both roles; fps of the three for two reported from the device (35-41, slowest 104-169 ms), no opinion on the play yet; Deep Dive not reported | `docs/motion-games.md` 13, `docs/two-player-games.md`, `docs/ui/two-players/` |
| F2 | Speed (0.42.0): pictures sent by the other core, light and power chip without pauses, faster shapes, program in PSRAM, cause of the slowest picture in Check-up; Tug of Worlds no longer slower when the planet grows (0.42.1); the same for every app, red button and battery without pauses, searches at 30 pictures a second (0.43.0) | tried on the device inside 0.44.0: "It all works" reported by the user; fps not measured again | `docs/speed.md` |
| N1 | From the StopWatch 0.49.0 (0.44.0): Spy Code for two, Black Hole, Marble Maze always new and with a hard level, ghost of the best flight, Pet that grows with the steps, with a shop and two more small games | 0.44.0 tried on the device: "It all works" reported by the user, without details: steps counted, standby with Count Steps and fps not given | `docs/motion-games.md` 14, `docs/two-player-games.md`, `docs/phases-4-6.md`, `docs/phase-8.md`, `docs/ui/new-games/` |

### Resuming

Update this section before every interruption: what is halfway, what blocks, next step.

- **Repository in English:** on request of the user, documents and this file were translated after 0.29.0. New ones are written in
  English; screenshots with sample data in English.
- **AI assistant:** steps 1-3 done in 0.25.0, tests in `docs/ai-assistant.md`. Next, on request: Note taker and voice.
  The user enters the key from the phone: never in chat, in the repository or in the logs.
- `README.md` is the home of the project on GitHub, for who does not know it: a new app goes in its table too. Its strips of pictures come from
  `docs/ui/` with `tools/readme_images.py`.
- **Towards 1.0:** the user has to choose among the proposals of `docs/version-1.0.md`.
- **Next step:** the user was installing 0.24.0, outcome not reported; 0.35.0 being installed on 2026-12-28, outcome to ask; 0.38.0 is on the device; 0.41.0 (it contains 0.40.0) is on the device, the user notices slow pictures: 0.43.0 (`docs/speed.md`; Quick Notes moved to Daily) answers, and it is in 0.44.0, that "all works" for the user; 0.44.0 on
  `capitano` since 2027-01-02 with the ok of the user (0.26.0 to
  0.29.0 not reported). Tests of 0.30.0 in `docs/system.md`, Menu. Tests of 0.29.0 in `docs/shortcuts.md`. Tests of 0.28.0 in `docs/review-0.28.0.md`. Tests of Water and Pet
  in row Q. Tests of `docs/lan-ports.md` and `docs/phase-11.md`, first of all Power Save (the sleep of the processor cannot be
  tried in the simulator; if it gives trouble it is turned off in Settings, Battery). Then those of `docs/system.md` and
  `docs/phase-10.md` (no outcome reported for 0.19.0, 0.20.0 and 0.23.0).
  If the user says that the alarm does not turn the device on from off, see the limits in `docs/alarm.md`: try powering off from
  the firmware (double click read by the software, timer, then `shutdown()`);
  the user chooses among the proposals of `docs/ideas.md` (second series with codes D, L, T, G, S; then LED and first series).
  After the flash of 0.18.0 the user said "Tiny planet is a little masterpiece": do not change `planet_rules`. Opinions on the
  single games are missing; fps of five games in `docs/motion-games.md`, maybe of the StopWatch: Sky Glider at 26, before 0.42.0. Fps of the others still to ask. Each motion game is a `motion_game::MotionGame` (`common/motion_game`); the
  flying ones use `common/flight`.
- A new game with a record must be added to `scores::AllGames`, before Daily Challenge: it changes the order of the challenges.
  An app opens another one with `launcher::openNext()`. The sound of the microphone is read with `Hal::recentSound()`.
- Code read again and tried with random buttons: outcome and accepted limits in `docs/review-0.11.1.md`; `tools/simu_monkey.py`
  repeats the test.
- LVGL is only for the fonts: no display, tasks or widgets. The 100x100 icons are `GFX_INDEXED_RUNS` (256 colors at most) and are
  drawn with `gfx::drawImage()`; small moving shapes with `gfx::Polygon`. New code that works pixel by pixel must be added to the
  files with `-O2` in `main/CMakeLists.txt`: the rest is compiled for size.
- `fetch_repos.py` applies two separate patches to esp-wifi-connect and compresses its page: the first one must not change, those
  who have already applied it would get an error.
- To talk to a device of the network: `Hal::startServiceCheck()`; check of the subnet in `hal/neighbour.h`.
- The tests of Phases 4-8 are still missing: from the log the lines `HAL-OTA: running`, `HAL-WIFI-SCAN`, `HAL-BLE`, `HAL-MEMO` and
  the fps of the games. Home, Wake-on-LAN, Ping and Password only on request.
- Those who update from 0.15.0 or earlier with PlatformIO must delete `.pio` and `sdkconfig.capitano` (`build` and
  `sdkconfig` with idf.py): `sdkconfig.defaults` has changed. An `#error` in `main/hal/hal_display.cpp` is a reminder.
- BLE was enabled before knowing the heap of the device: `hal::internal::bleStart()` measures it and gives up if it is not enough.
  With the real values correct the thresholds in `main/hal/hal_ble.cpp`. `wifiRelease()` frees the Wi-Fi driver first.
- To reuse: `common/list_view` (list and detail), `common/game` (engine), `common/name_view` (writing with the buttons, passwords
  too), `common/connection` (Wi-Fi on demand), `common/network_join` (password, test and saving of a network) and `network_consent` (confirmation per network, needed by Ping too),
  `common/qr_view`, `common/web`, `common/ble`, `Hal::httpGet`/`httpPost`/`httpUpload`, `common/text_view` (long text, with
  accents), `common/text_file`, `Hal::startWebForm`/`startWebSite`, `Hal::loadAppText`/`saveAppText` (NVS).
- Simulator: `CHAIN_CAPTAIN_SIMU_STEPS` (steps of the day, all at once), `_WIFI_SCAN`, `_BLE_SCAN`, `_HTTP`, `_POST`, `_POST_BODY`, `_FORM`, `_NO_WIFI`, `_WEATHER_CODE`,
  `_NTP` (time of the network, seconds since 1970), `_TIMEZONE` (a time zone already chosen), `_CRASH`, `_GUARD`, `_BLE_REMOTE`, `_UPLOAD`, `_MEMO`, `_JOIN`, `_IRDB`, `_IR`, `_NOISE`, `_I2C`, `_LAN_NEW`, `_WAKE_LOG`, `_REST` (=1: on
  battery, the log tells when it rests), `_SCREEN_OFF` and `_SPLASH` (seconds), `_SPEED` (how much faster time goes with the display off), `_CLOCK` (startup time, seconds since 1970); the
  step `wifi:high` of `tools/simu_shot.py`, after the app opens, simulates the connection. `SIMU_SHOT_STORAGE` gives a starting
  memory, `SIMU_SHOT_KEEP` keeps the final one. It starts on the dashboard: `ok` opens the menu, where `prev` goes to Settings, Games, Tools, Lab, Control, Daily, Favorites.
- Every app draws with `gfx::fillSmoothCircle(canvas, ...)` and the others of `common/gfx/smooth_shapes.h` (`fillArc()`, `fillRectAlpha()` too), not with
  the functions of the library. What moves without an end, as the dot of a search, is drawn at most 30 times a second. The display
  is used by the task of `PictureSender`: call `picture_sender.wait()` before talking to the panel. In a game no call of `ioe()` or `pmic()`: a lost message
  stops it for 50 ms. `ioeSend()`, `ioeRead()` and `pmicRead()` do not wait; the red button
  only with `readPowerButton()`: each reading makes the chip forget the press.
- The main loop is `common/main_loop`: alarms (`alarms::service()`), then app, then display. An app that must not be interrupted
  calls at each cycle `screen_off::stayOn()` (display on) and `alarms::service().hold()` (microphone or installation).
- The loop slows down to 8 ms when nothing changes: whoever must be read more often without pictures, buttons, movement, sound or
  infrared should add its condition to `Hal::feedTheDog()`. The motion sensor turns itself off after 3 seconds.
- An app that must go on with the display off calls `power_save::keepRunning()` at each cycle: otherwise, on battery, it is closed after
  10 minutes with the radio on, or before Power Off. `presentGfx()` draws nothing while the panel sleeps. `sdkconfig.defaults`
  changed in 0.31.0 (`CONFIG_PM_ENABLE`) and in 0.42.0 (`CONFIG_SPIRAM_XIP_FROM_PSRAM`): delete `sdkconfig.capitano`. Never below 80 MHz.
- New work in its own task, or hardware that does not stand sleep, must be added to the conditions of `Hal::rest()`
  (`main/hal/hal_rest.cpp`); a new pin to keep driven, to `keepPins()`.
- Deep rest (0.32.0): after 5 minutes in the dark the panel and the codec have no current and the bus must stay silent. A new
  reading that goes on in the dark must keep its last value while `isDeepResting()`. `pmic()` and `ioe()` wake their chips: call them
  each time, do not keep the pointer. Next on request: deep sleep after 30 minutes (point 4 of the proposals, 0.33.0).
- What deletes or renames signals and macros of Remotes must tell `quick_keys` (`key_store.h`) and `launcher::*MacroShortcut`. Simulator:
  `CHAIN_CAPTAIN_SIMU_IR_STORED` gives a signal to the slots of a prepared `ir/remotes.dat`.
- Endless sounds: `audio::set_source()`; `audio::use_sample_rate()` must go back to `audio::UsualSampleRate`. The app calls
  `power_save::keepRunning()` while it plays.
- Buttons with the display asleep pass through `main/hal/wake_guard.h`; whoever draws in the dark and wants them calls
  `screen_off::useWakingPress()`.
- A new setting goes in the `build...()` of its page in `app_settings.cpp`, saved with `change()` or `saved()`: `docs/settings.md`.
- `common/link` and the rules of the games for two are the same files on the StopWatch: a changed message needs a new `ProtocolVersion` and the
  change on both. A new game for two is a `duo::DuoGame`; two simulators together: `tools/simu_duo.sh`, with `DUO_RANDOM` for the same game each time.
- LEDs: only through `Hal::setRgbColor()`; in standby `hal::internal::ledsSetDark()` keeps them off. The red one of the charge is not ours.
- Pocket tools, Assistant steps and defensive ideas proposed in chat (codes C, M and X) wait for the user: `docs/ideas.md`, third series.
- **0.44.0:** to ask: are the steps counted right (`Hal::stepCount()`, `app_pet/pet_steps.*`), and the standby with Count Steps. A flying game is a
  `flight::GhostGame`; `MotionGame::choosePage()` tells which title page was chosen, `common/game` has `choice()` and `choose()`. The saved `pet` text and
  Pet Visit did not change: the rest is in `pet_home`. `GameId::SpyCode` is the last of the list, same `ProtocolVersion`. The same files as on the
  StopWatch, tests too: the rules of these games, `ghost_track`, `pet_home`, `pet_games`. `hal_imu.cpp` is not: the axes have other signs.
- The StopWatch v1.0.1 of the user runs its own Capitano (`mirtill000/stop-watch`, 0.49.0), followed **in another session**: do not work on
  it from here. This repository is for the Chain Captain, with its square display. Its repository is confirmed by the user. Games for the two
  devices: `docs/two-player-games.md`; the other proposals, codes W up to W24, in `docs/two-devices.md`. Keep the rules of new games without display and hardware: they will be shared.
- Clock: `Hal::clockChanges()` tells a clock that was set from daylight saving time. Between two local times use
  `alarms::realSecondsBetween()`, never a subtraction, if it becomes a real wait. Zones in `app_settings/time_zones.h`.
- Settings memory (NVS) is 24 KB: a text longer than about 500 bytes goes in the storage, with `common/text_file`.
- What must be read on the device goes in Check-up (`app_settings/pages/checkup.cpp`); the frames of the games in `common/frame_log`: `Timed` tells
  which part takes the time, and a new slow part needs its own.
- Dashboard tiles: `app_launcher/shortcut.h`; macros are sent with `remotes::MacroPlayer`.
- The OTA public key is on `origin/capitano`, created by the user on their computer: do not generate it again or change it.
  `tools/release.py`, run by the user, compiles, signs and publishes the release. Without a key Update is disabled.
- Remotes reuses the menu of Settings and the IR files of IR Copy, which stays unchanged. `common::Worker` runs files and network
  outside the main loop: use it in the next apps too. The simulator is compiled in C++17.
- The migration from 0x590000 is in `main/hal/storage_migration.cpp`; FAT is without long names: only 8.3 names.
- OTA: `main/hal/ota_receiver.cpp` (package and download), `hal_ota.cpp` (task and state), `tools/ota.py` (keys and signature).
  In the simulator `CHAIN_CAPTAIN_SIMU_OTA` chooses the outcome. The real key is generated only on the computer of the user.
- About still shows "V0.2" (original screen); the version of Capitano is `PROJECT_VER`, visible at startup, in Update and in
  Settings, Device check, Version, where five presses open About. That page begins with the joke of a crash: never open it at once.
- Folders, also inside another one (`parentOf()`): the apps are registered with `launcher::installInFolder()` in `main/main.cpp` and `simu/main.cpp`. Empty folders show
  "No apps yet". Icons: SVG in `main/assets/images/` with outline `#FFFDEA` and background `#F4F4F5`.
- PlatformIO does not notice new source files in a build already configured: after adding some, delete `.pio`.
- The build of the firmware needs `dl.espressif.com`, `components.espressif.com` and `components-file.espressif.com`,
  already enabled in the Default cloud environment.
- Cloud containers are temporary: always publish the work on `origin/capitano` (authorized by the user).
- `pio run -t upload` writes only 0x0, 0x8000, 0x10000 (otadata) and 0x20000 and leaves NVS and storage. With a new
  `partitions.csv` review `platformio.ini` and, if `sdkconfig.defaults` changes, delete `sdkconfig` and `sdkconfig.capitano`. Never
  `-t erase`.
- The device cannot be reached from the cloud container: backup, flash and tests are done from the computer of the user.

## How to work

- Autonomously, one phase at a time, with a commit for each app.
- Stop and ask for the ok **only**: before each flash, before deleting data on the device, for physical tests, or if a choice is
  irreversible.
- Try everything in the simulator first, look at the screenshots and save them in `docs/ui/`. The simulator does not test radio,
  IR, memory or consumption: always tell apart "compiled", "seen in the simulator", "tried on the device".
- Do not invent APIs, pins or versions: verify them in the downloaded sources.
- Small and isolated changes, to be able to merge the upstream updates.
- End of a phase: firmware and simulator compile, original apps unchanged; size of the firmware and minimum heap written down in
  `docs/size.md`.

## Graphics

- The existing screens stay identical, except startup and screensaver, changed on request. The new ones must look like the work of
  the same author: pastel background for each app, dark text of the same hue, large rounded shapes, Noto Sans, few words, spring
  animations.
- Launcher: background `#CBDEEE`, selector `#899BB9`, name bar `#6C7FA2`, tiles `#F4F4F5`, flat 100x100 icons with a thick outline
  and 2-4 pastel colors.
- Reuse `status_bar`, `toast`, `key_manager`, `screensaver`, sounds and menu of Settings (`main/apps/common/`,
  `main/apps/app_settings/view/menu/`).
- PREV/NEXT scroll, OK confirms, a short press of the red button = Home. Nothing else on the red button.
- First screen: the dashboard (`main/apps/app_launcher/view/dashboard.cpp`). The red button in the menu returns there.
- Menu, in the order asked by the user: Favorites, the folders Daily (since 0.42.2 with Quick Notes, the original Recorder), Control (since 0.30.0),
  Lab, Tools and Games, which open the same carousel with their own apps, and Settings last. The content of each one is in
  `docs/system.md`; no more than about 10 items in a list. Whoever renames an app should update `RenamedApps` in `shortcut.cpp`. Chain IoT
  was removed (last commit: `3c70f7d`).

## Features

A = first version, B = later, C = if there is room left.

| Group | Pr. | Feature |
|---|---|---|
| Extensions | A | IR Copy: more slots, names, collections per appliance, macros. Signals already saved stay readable |
| Extensions | B | IR Copy: import/export of Flipper Zero `.ir` files, parsed and raw |
| Extensions | B | Recorder: longer recordings in ADPCM, upload to a local endpoint |
| Daily | A | Weather (Open-Meteo), QR (guest Wi-Fi, contact, link) |
| Daily | B | Home (MQTT / Home Assistant, buttons from JSON), Remote (BLE HID) |
| Lab | A | Wi-Fi Scan, BLE Scan |
| Lab | B | Wi-Fi Channels, Wi-Fi Signal, Wi-Fi Guard (counts deauths, reports known SSIDs with new BSSIDs), BLE Finder, BLE Trackers, LAN Devices (ARP, mDNS) |
| Lab | C | LAN Ports, IR Analyzer |
| Tools | B | Wake-on-LAN, Ping, Password (`esp_random` with the radio on, never saved) |
| Tools | C | Noise (relative level), I2C Scan (Grove port) |
| Games | A | Snake, Marble Maze by tilting, Reflex, Dice |
| Games | B | Bricks, Sequence, 2048 by tilting |
| Games | C | Pet |

Games: shared engine, records in NVS, original names and graphics.

### Do not implement

- 2FA codes.
- Features without hardware: sub-GHz, NFC, RFID, iButton, 5 GHz Wi-Fi, Bluetooth Classic. No fake menu items.
- Deauth, fake access points, portals for credentials, BLE spam, capture of handshakes or of the traffic of others, jamming,
  HID payloads.

## Technical constraints

- Each new HAL function goes both in `main/hal/` and in `simu/hal/`. Each app is registered both in `main/main.cpp` and in
  `simu/main.cpp`.
- In `onClose()` release radio, IR, audio and memory. No blocking waits in `onRunning()`: network and files in separate tasks,
  results through a queue.
- The files in `main/assets/res_c/` are generated: change `manifest.json` and generate again.
- Wi-Fi scan and BLE never together. Enable NimBLE only after measuring the internal heap, initialize it when the BLE apps open and
  free it when they close.
- The IR receiver is demodulated at 38 kHz: the original carrier cannot be measured. After a send discard the echo.
  Microphone and speaker never together.
- Partitions (the original uses 8 MB out of 16):

  | Name | Offset | Size |
  |---|---|---|
  | nvs | 0x9000 | 0x6000 |
  | phy_init | 0xF000 | 0x1000 |
  | otadata | 0x10000 | 0x2000 |
  | ota_0 | 0x20000 | 0x500000 |
  | ota_1 | 0x520000 | 0x500000 |
  | storage | 0xA20000 | 0x5E0000 |

  **Moving storage again would erase IR signals and recordings: warn the user first.** `hal_fs.cpp` mounts with
  `format_if_mount_failed = true`, so a new partition is formatted at the first startup without asking.

## Security

- Never write eFuses; do not enable secure boot or flash encryption.
- Passive Lab. LAN Devices, LAN Ports and Ping only on the connected subnet and with confirmation at the first use on each network.
- Wi-Fi Guard reads only headers of management frames and does not save packets.
- No secrets in the repository or in the logs.
- Verify the signature of the OTAs in the application; the private key stays outside the repository.
- Keep the licenses. Do not add to the repository the cat sprites, which have a separate license.

## Phases

0. Original simulator and firmware compiled without changes. Backup of the 16 MB: verify 16777216 bytes and SHA-256,
   write `docs/restore.md`. Then, with the ok of the user, flash of V0.2 and guided check of each app.
1. Folders in the launcher, with Dice as the test app.
2. 16 MB partitions and signed OTA with return to the previous version.
3. Extended IR Copy and macros: it must control two real appliances.
4. Wi-Fi Scan and BLE Scan: 20 alternating openings without restarts or loss of heap.
5. Game engine, Snake, Marble Maze, Reflex: stable 30 fps.
6. Weather and QR: without a network, a clear message.
7. B features, one at a time, with a verification criterion written first.
8. C features, only if the firmware stays under 85% of the partition.

## Commands

```bash
# Simulator (libsdl2-dev, cmake, ninja)
(cd simu && python3 ./fetch_repos.py)
cmake -S simu -B simu/build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build simu/build

# Screenshots without a display
python3 -m venv .venv && .venv/bin/pip install -r main/assets/requirements.txt pyzmq mss python-xlib
xvfb-run -a -s "-screen 0 800x600x24" .venv/bin/python tools/simu_shot.py docs/ui/NAME shot:launcher ok wait:1.5 shot:app

# ESP-IDF, if missing
git clone -b v5.5.5 --depth 1 --recurse-submodules --shallow-submodules https://github.com/espressif/esp-idf.git ~/esp/esp-idf
~/esp/esp-idf/install.sh esp32s3 && . ~/esp/esp-idf/export.sh

# Firmware (ESP-IDF v5.5.5 active)
python3 ./fetch_repos.py && idf.py build

# Firmware with PlatformIO (pioarduino 55.03.312-1, same ESP-IDF 5.5.5): the user flashes this way, via USB-C
python3 ./fetch_repos.py && pio run            # then, after backup and ok: pio run -t upload

# Logic tests, without hardware
cmake -S tests -B tests/build && cmake --build tests/build -j && ctest --test-dir tests/build --output-on-failure

# Assets (lv_font_conv 1.5.3 in PATH or in LV_FONT_CONV)
.venv/bin/python main/assets/generate_assets.py [--check]
```

The simulator uses the keys A/D for PREV/NEXT, E for OK, Q for the red button. The movement keys are in
`simu/README.md`; `tools/simu_shot.py` presses them with `key:NAME:SECONDS` (`pip install python-xlib` needed).
