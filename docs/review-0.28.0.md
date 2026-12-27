# Fixes and consumption, version 0.28.0

Analysis of 0.27.0 asked by the user, who then chose points 1-6 and B, C, D, and asked for a more realistic aquarium
(`docs/system.md`). Status: compiled, tested with logic tests and in the simulator. Nothing has been tried on the device yet.

## Fixes

| | Defect | Now |
|---|---|---|
| 1 | With two snoozed alarms, the second deleted the first | each rings again after its own 5 minutes |
| 2 | An alarm that was snoozed, then turned off, changed or deleted, rang anyway | the snooze goes with it. A "Once" alarm, which turns itself off, stays pending |
| 3 | A timer that ended during a recording disappeared if an alarm came afterwards | they ring one after the other; the same for reminders and snoozes |
| 4 | A failed battery reading showed 0% and could block Update | the last value read stays |
| 5 | Percentage proportional to the voltage, from 3.3 to 4.2 V | typical curve of a lithium cell, average over 8 seconds (`main/hal/battery_gauge.h`) |
| 6 | Faulty clock, motion sensor, LED, infrared or audio: endless restarts | it turns on anyway, without that feature; the log tells which. Power, buttons and display remain essential |

The battery curve is the usual one of lithium cells, not a measurement of this battery: at half charge it may show a different
value from before.

## Consumption and memory

- **Main loop:** after half a second without new pictures, buttons, motion readings, sounds, microphone or infrared the loop runs
  every 8 ms instead of 1. `Hal::feedTheDog()`, constants `IdleAfterMs` and `IdleCycleMs`.
- **Motion sensor:** it turns off after 3 seconds without readings (`imuUpdate()` in `main/hal/hal_imu.cpp`). The first reading
  turns it back on and waits once for 70 ms, so that no app sees old values. Motion Guard and the alarm to shake read it all the
  time and keep it on.
- **Date and time in Settings:** the labels are written by the compiler and stay in flash, about 6 KB of internal memory less
  after opening the page. Texts identical to the previous ones, compared one by one.

Not done, because not requested: drawing and sending the picture in parallel, a rare race when Wi-Fi closes.

## Tests

- `tests/alarm_service_test.cpp`: the real service with fake clock, memory and screen (`tests/alarm_stub/`).
- `tests/battery_gauge_test.cpp`: curve, failed readings, disturbances.
- `tests/aquarium_test.cpp`: shakes from 3 to 7 per second, up to 90 degrees.

## Tests on the device

| What to do | Expected result |
|---|---|
| Two alarms two minutes apart, snooze both | both ring after 5 minutes |
| Snooze an alarm and then delete it | it no longer rings |
| Dashboard left alone for a minute, then press the buttons quickly | no press lost |
| Open Bubble Level, Dice, Pomodoro and a game after a minute of menu | movement answers at once; `BMI270 off` in the log during the menu |
| Motion Guard and "Shake" alarm with the display off | they work as before |
| Battery percentage | it goes down without jumps, never 0% for a moment |
| Shake the aquarium hard | the fish stay visible |
