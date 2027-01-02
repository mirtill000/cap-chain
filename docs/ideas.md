# Proposals

The proposals for 1.0 are in `docs/version-1.0.md`.
Nothing is decided: only what the user chooses gets made. (E) improvement, (N) new app.

## Third series, after 0.33.0

Proposed in chat with codes C (Assistant) and M (pocket tools). **Done, 0.34.0:** M15 timers with a name, M25 Your Turn. The others
wait for the choice of the user.

Codes F are ideas from the Unleashed firmware. **Done, 0.35.0:** F1 known protocols, F2 Quick Keys, F12 Meteor Field
(`docs/quick-keys-and-meteors.md`). BadUSB and USB typing were left out: no HID payloads. X are defensive ideas for Lab, still to choose.

Codes W are games between two devices: `docs/two-devices.md`.

## Second series, after 0.23.0

The codes are for choosing: D Daily, L Lab, T Tools, G Games, S system.

- D1 (N) Morning: once the alarm is stopped, a page with weather, appointments and reminders.
- **Done, 0.24.0.** D2 (E) Alarm: gradual wake-up, with light and volume that grow.
- **Done, 0.24.0.** D3 (E) Alarm: to stop it, shake the device or hold it level.
- **Done, 0.36.0** (Sound Maker). D4 (N) Sleep Sounds: generated rain, waves and wind, with a sleep timer.
- D5 (N) Medicine: reminders with confirmation and history.
- D6 (N) Flashcards: cards loaded from the phone, repeated when they are about to be forgotten.
- D7 (N) Air: air quality and pollen, from Open-Meteo.
- D8 (N) Mood: the mood of the day with one button, and a chart of the month.
- D9 (N) Water: glasses of water and reminders.
- D10 (E) Pomodoro: history of the week and goal of the day.
- L1 (N) Wi-Fi Log: signal and drops of your own network over hours, in a chart.
- L2 (N) Speed Test: Internet speed and response times.
- L3 (E) Remotes: the same buttons on a page of the phone, and Capitano sends the infrared.
- L4 (E) BLE Remote: Presenter, slides with a timer and a warning in the last minutes.
- L5 (E) BLE Remote: camera shutter with a countdown.
- **Done, 0.24.0.** L6 (N) Beacon Reader: explains what the BLE beacons nearby transmit.
- L7 (N) Who's Home: tells when your own phone joins or leaves the network.
- L8 (N) Web Buttons: buttons that call an address of the local network.
- L9 (N) IR Link: two Capitanos exchange scores and short texts by infrared.
- L10 (E) Wi-Fi Guard: history of the warnings with date and time.
- T1 (N) Battery: consumption over time and estimated battery life.
- T2 (N) Turntable: speed of a record player with the gyroscope, 33 and 45 rpm.
- T3 (N) Steps: step counter with a goal.
- **Done, 0.24.0.** T4 (N) Motion Guard: sounds if someone moves the device.
- T5 (N) Sound Alert: warns when a noise goes over a threshold.
- **Done, 0.36.0** (Sound Maker). T6 (N) Tone: sound generator and speaker test.
- T7 (N) Morse: text as sound and light, and exercises with the buttons.
- T8 (N) Intervals: timer for workouts, work and rest.
- T9 (N) Converter: measures, temperatures and currencies.
- T10 (N) Jump: height of a jump from the time in the air.
- G1 (N) Space Patrol: a spaceship steered by tilting against waves of invaders.
- **Done, 0.24.0.** G2 (N) Ski Slalom: down through the gates, by tilting.
- G3 (N) Tower: blocks to stack at the right moment; the tower sways with the device.
- G4 (N) Bee Garden: a bee gathers pollen and makes the garden bloom.
- G5 (N) Minefield: minesweeper with the buttons.
- G6 (N) Picture Cross: hidden pictures to uncover with numbers.
- G7 (N) Sea Battle: battleship between two Capitanos by infrared.
- **Done, 0.44.0.** G8 (E) Marble Maze: ever new mazes and hard levels.
- **Done, 0.44.0.** G9 (E) Flying games: the ghost of your own best flight.
- **Done, 0.44.0.** G10 (E) Pet: grows with your steps, has objects and small games.
- **Done, 0.24.0.** S1 (E) Power saving: processor at rest with the display off, to last longer.
- S2 (E) LED for notifications, with brightness and silence at night (see below).
- **Done, 0.24.0.** S3 (E) Dashboard: more tiles, to choose and scroll.
- **Done, 0.24.0.** S4 (E) Favorites: the favorite apps in a folder of their own.
- S5 (E) Gestures: face down silences or snoozes the alarm.
- **Done, 0.24.0.** S6 (E) Night mode: dark colors and lower light in the evening.
- **Done, 0.24.0.** S7 (E) Aquarium: day, sunset and night with the real time.
- S8 (E) Aquarium: decorations to unlock with the trophies.
- **Done, 0.24.0.** S9 (N) Snow Globe screensaver: a snow globe to shake.
- **Done, 0.24.0.** S10 (E) Quick Notes: a reminder at a chosen time on a voice note.

Limits: L9 and G7 need two devices. L2, T9 (currencies) and D7 need the Internet. S1 and T10 depend on tests on the device.
T5 and D3 keep the microphone or the sensor busy. The hardware has no GPS or compass.

## First series, after 0.18.0

Done in 0.20.0: Night Clock, Stopwatch, Tuner, Spectrum, Light, the protractor and, in Games, 1, 2, 3, 4, 9 and 10
(`docs/phase-10.md`).

### Daily

1. (N) Agenda: the next appointments from an ICS calendar, on the dashboard too.
2. (N) Lists: shopping and things to do, written from the phone and checked off with the buttons.  **Done, 0.25.0.**
3. (N) Habits: habits of the day, with the streak of good days.
4. (N) Countdown: days left to birthdays, trips and deadlines.
5. (N) Sun & Moon: sunrise, sunset and moon phase, without a network.
6. (N) Breathe: guided breathing, with a circle that grows.
7. (N) World Clock: the time in other cities.
8. (N) Night Clock: a clock with minimal light, for the bedside table.
9. (E) Weather: rain hour by hour and an "umbrella" notice on the dashboard.
10. (E) Alarm & Timer: different alarms for each day, and snooze by turning the device over.

### Lab

1. (N) Sensors: temperature and humidity from BLE BTHome thermometers nearby, only listening.
2. (E) Universal: air conditioners with temperature, mode and fan.
3. (E) Remotes: gestures, such as a flick to the right for the next channel.
4. (E) BLE Remote: air pointer with the gyroscope.
5. (E) Remotes: macros at a chosen time.
6. (N) Signal Walk: chart of the Wi-Fi signal while walking around the house, room by room.
7. (N) Net Check: gateway, DNS, Internet and response times, with the likely cause of the fault.
8. (E) LAN Devices: names chosen by the user and when last seen.
9. (E) BLE Finder: a sound that gets faster when closer.
10. (E) IR Analyzer: comparison of two signals.

### Tools

1. (N) Backup: signals, notes, scores and settings to the phone, and back.
2. (N) Stopwatch: stopwatch with laps.
3. (N) Tuner: for musical instruments.
4. (N) Metronome: sound, light and tempo tapped with the buttons.
5. (N) Spectrum: frequencies of the sound in real time.
6. (N) Light: torch with display and LED, colors and SOS.
7. (N) Vibration: size and frequency of vibrations, such as those of a washing machine.
8. (N) Grove Sensors: readings from the M5Stack units found by I2C Scan.
9. (N) Counter: counter with several entries.
10. (E) Bubble Level: protractor, with an angle relative to a chosen zero.

### Games

1. (E) Gone Fishing and Aquarium: the fish that were caught live in the screensaver.
2. (E) Tiny Planet: moons, rings and planets to unlock.
3. (N) Trophies: medals and records of all the games in one place.
4. (N) Daily Challenge: one game a day, the same for everyone, with a streak of days.
5. (N) Captain's Voyage: a sailing boat among islands, with the wind to use.
6. (N) Deep Dive: a submarine in the dark, with sonar.
7. (N) Mini Golf: tilt to aim, flick to shoot.
8. (N) Pinball: PREV/NEXT for the flippers, a shake to nudge.
9. (N) Beat Tap: rhythm with the three buttons. Made in 0.20.0, removed in 0.40.0.
10. (E) Flight School: the four flying games in a career with licenses.

## LED

Today it turns on only in the test of Settings and in Light. It is a single color LED, driven over I2C: good for steady
colors and flashes, not for very fast effects. Proposals to choose from:

1. Notifications: battery low, fully charged, alarm or timer ringing, missed reminder.
2. Pomodoro: one color for work and one for the break, to see it from afar.
3. Remotes and macros: green flash when a signal is sent, red if it fails.
4. Recording: steady red while the microphone records.
5. Wi-Fi Guard: red when it finds something. BLE Finder: blinks faster when closer.
6. Tuner: red, yellow and green while getting closer to the note.
7. Games: a flash for medals and records.
8. Weather: light blue in the morning if an umbrella is needed.
9. Night Clock: a dim red courtesy light in place of the display.
10. Settings: on or off, brightness and silence at night. Needed before all the others.
