# Size and memory

Minimum heap measured on the device; the simulator does not test it.

| Phase | Firmware (bytes) | App partition | Use | Minimum internal heap | Minimum PSRAM |
|---|---|---|---|---|---|
| 0, original V0.2 | 2476912 | 5767168 (factory) | 42.9% | to measure | to measure |
| 1, folders and Dice | 2586256 | 5767168 (factory) | 44.8% | to measure | to measure |
| 2, 16 MB partitions and Update | 2631120 | 5242880 (ota_0 / ota_1) | 50.2% | to measure | to measure |
| 3, Remotes | 2695296 | 5242880 (ota_0 / ota_1) | 51.4% | to measure | to measure |
| 4, Wi-Fi Scan (without BLE) | 2727600 | 5242880 (ota_0 / ota_1) | 52.0% | to measure | to measure |
| 4-6, BLE Scan, games, Weather and QR | 3168160 | 5242880 (ota_0 / ota_1) | 60.4% | to measure | to measure |
| 7, B features without Home and Tools | 3564560 | 5242880 (ota_0 / ota_1) | 68.0% | to measure | to measure |
| M, motion modules and Motion Test | 3605792 | 5242880 (ota_0 / ota_1) | 68.8% | to measure | to measure |
| 0.9.0, Add network and Saved networks | 3614624 | 5242880 (ota_0 / ota_1) | 68.9% | to measure | to measure |
| 0.10.0, Universal (database not included) | 3655136 | 5242880 (ota_0 / ota_1) | 69.7% | to measure | to measure |
| 0.11.0, Phase 8 and dashboard, without Chain IoT | 3663728 | 5242880 (ota_0 / ota_1) | 69.9% | to measure | to measure |
| 0.11.1, review | 3663872 | 5242880 (ota_0 / ota_1) | 69.9% | to measure | to measure |
| 0.12.0, improvements | 3713760 | 5242880 (ota_0 / ota_1) | 70.8% | to measure | to measure |
| 0.13.0, Safe Cracker and flow of the motion games | 3745952 | 5242880 (ota_0 / ota_1) | 71.4% | to measure | to measure |
| 0.14.0, Gyro Pong | 3773376 | 5242880 (ota_0 / ota_1) | 72.0% | to measure | to measure |
| 0.15.0, Lighthouse, Tea Time, menu reordered | 3828960 | 5242880 (ota_0 / ota_1) | 73.0% | to measure | to measure |
| 0.16.0, optimization (`docs/optimization.md`) | 2340784 | 5242880 (ota_0 / ota_1) | 44.6% | to measure | to measure |
| 0.17.0, Sand Art, Tiny Planet, Gone Fishing, Moon Lander | 2395808 | 5242880 (ota_0 / ota_1) | 45.7% | to measure | to measure |
| 0.18.0, Final Approach, Paper Pilot, Sky Glider, Mail Plane | 2437344 | 5242880 (ota_0 / ota_1) | 46.5% | to measure | to measure |
| 0.19.0, Capitano startup, Aquarium | 2447168 | 5242880 (ota_0 / ota_1) | 46.7% | to measure | to measure |
| 0.20.0, twelve improvements (`docs/phase-10.md`) | 2510192 | 5242880 (ota_0 / ota_1) | 47.9% | to measure | to measure |
| 0.21.0, menu items | 2510448 | 5242880 (ota_0 / ota_1) | 47.9% | to measure | to measure |
| 0.22.0, reliable alarm | 2514416 | 5242880 (ota_0 / ota_1) | 48.0% | to measure | to measure |
| 0.23.0, fish and light of the screensaver | 2526320 | 5242880 (ota_0 / ota_1) | 48.2% | to measure | to measure |
| 0.24.0, twelve improvements (`docs/phase-11.md`) | 2594080 | 5242880 (ota_0 / ota_1) | 49.5% | to measure | to measure |
| 0.24.1, new startup | 2590208 | 5242880 (ota_0 / ota_1) | 49.4% | to measure | to measure |
| 0.25.0, Lists and Assistant (`docs/ai-assistant.md`) | 2666608 | 5242880 (ota_0 / ota_1) | 50.9% | to measure | to measure |
| 0.26.0, fingerprint in LAN Ports (`docs/lan-ports.md`) | 2685472 | 5242880 (ota_0 / ota_1) | 51.2% | to measure | to measure |
| 0.27.0, water of the aquarium and movement in Pet | 2694272 | 5242880 (ota_0 / ota_1) | 51.4% | to measure | to measure |
| 0.28.0, fixes, consumption and aquarium (`docs/review-0.28.0.md`) | 2700576 | 5242880 (ota_0 / ota_1) | 51.5% | to measure | to measure |
| 0.29.0, shortcuts (`docs/shortcuts.md`) | 2705936 | 5242880 (ota_0 / ota_1) | 51.6% | to measure | to measure |
| 0.30.0, menu reordered with inner folders | 2719152 | 5242880 (ota_0 / ota_1) | 51.9% | to measure | to measure |
| 0.30.1, connecting from Wi-Fi Scan | 2720688 | 5242880 (ota_0 / ota_1) | 51.9% | to measure | to measure |
| 0.31.0, battery (`docs/battery.md`) | 2730880 | 5242880 (ota_0 / ota_1) | 52.1% | to measure, Bluetooth first: frequency scaling takes some internal memory | to measure |
| 0.31.1, green LED off in standby | 2730960 | 5242880 (ota_0 / ota_1) | 52.1% | to measure | to measure |
| 0.32.0, deep rest and half light | 2732848 | 5242880 (ota_0 / ota_1) | 52.1% | to measure | to measure |
| 0.33.0, clock, settings memory, Check-up (`docs/reliability.md`) | 2748640 | 5242880 (ota_0 / ota_1) | 52.4% | now in Check-up: to report | to report |
| 0.34.0, timers with a name, Your Turn (`docs/timers-and-turns.md`) | 2781232 | 5242880 (ota_0 / ota_1) | 53.0% | in Check-up: to report | to report |
| 0.35.0, clean infrared, Quick Keys, Meteor Field (`docs/quick-keys-and-meteors.md`) | 2808528 | 5242880 (ota_0 / ota_1) | 53.6% | in Check-up: to report | to report |
| 0.36.0, Sound Maker (`docs/sound-maker.md`) | 2825392 | 5242880 (ota_0 / ota_1) | 53.9% | in Check-up: to report | to report |
| 0.36.1, Pocket Lock (`docs/pocket-lock.md`) | 2826448 | 5242880 (ota_0 / ota_1) | 53.9% | in Check-up: to report | to report |
| 0.37.0, Settings reorganized, Sync Now (`docs/settings.md`) | 2831664 | 5242880 (ota_0 / ota_1) | 54.0% | in Check-up: to report | to report |
| 0.38.0, games for two devices (`docs/two-player-games.md`) | 2895440 | 5242880 (ota_0 / ota_1) | 55.2% | with the radio on, in the log: to report | to report |
| 0.38.1, question before leaving a game for two | 2896384 | 5242880 (ota_0 / ota_1) | 55.2% | with the radio on, in the log: to report | to report |
| 0.39.0, Sumo and Defuse (`docs/two-player-games.md`) | 2921760 | 5242880 (ota_0 / ota_1) | 55.7% | with the radio on, in the log: to report | to report |
| 0.40.0, Sand Art and Beat Tap removed, time at startup | 2910288 | 5242880 (ota_0 / ota_1) | 55.5% | with the radio on, in the log: to report | to report |
| 0.41.0, Deep Dive, Blind Pilot, Liar's Dice, Tug of Worlds | 2961232 | 5242880 (ota_0 / ota_1) | 56.5% | with the radio on, in the log: to report | to report |
| 0.42.0, speed (`docs/speed.md`) | 2971104 | 5242880 (ota_0 / ota_1) | 56.7% | with the radio on, in the log: to report | to report |
| 0.42.1, background of Tug of Worlds | 2971792 | 5242880 (ota_0 / ota_1) | 56.7% | with the radio on, in the log: to report | to report |
| 0.42.2, Quick Notes in Daily | 2971776 | 5242880 (ota_0 / ota_1) | 56.7% | with the radio on, in the log: to report | to report |
| 0.43.0, fast drawing in every app | 2970032 | 5242880 (ota_0 / ota_1) | 56.6% | with the radio on, in the log: to report | to report |
| 0.44.0, Spy Code, Black Hole, mazes, ghost, steps of Pet | 3020032 | 5242880 (ota_0 / ota_1) | 57.6% | with the radio on, in the log: to report | to report |

Since Phase 2 the firmware writes the minimum heap in the serial log 15 s after startup (`HAL-OTA: running ...`).
When Wi-Fi Scan closes it writes the free internal heap, the largest block and the minimum (`HAL-WIFI-SCAN: stopped ...`): these
are the values to know before enabling NimBLE.

Voice Memos writes in the log the free PSRAM before recording (`HAL-MEMO: PSRAM free ...`) and, at the end, the length of the
sound and the time elapsed: if they differ, samples were lost. The Bluetooth apps write the heap with `HAL-BLE`.

The `HAL-MEMORY` line in the log, when Motion Test closes, reports free and minimum memory, internal and PSRAM.
