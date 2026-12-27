# Twelve improvements, version 0.24.0

Chosen by the user among the proposals of `docs/ideas.md` (codes in brackets). Status of all of them: compiled and seen in the
simulator; to be tried on the device. Screenshots in `docs/ui/phase11/`.

## System

- **Power Save (S1)**: with the display off, on battery, the processor sleeps in slices of 90 ms (`Hal::rest()`,
  `main/hal/hal_rest.cpp`). Alarms and apps run between one slice and the next. The three buttons wake it at once, the red one
  within a slice. It does not sleep with USB plugged in, a sound, the microphone, Wi-Fi or Bluetooth on, infrared active or a
  job in progress. Longer slices and more since 0.31.0: `docs/battery.md`. It is turned off in Settings, Battery, Power Save. The launcher and Motion Guard give back the Wi-Fi driver,
  which would otherwise prevent the rest. During sleep ESP-IDF disconnects the pins: those of I2C, display, audio and infrared
  are excluded. On waking the log reports `HAL-REST: rested for ...`.
- **Night Mode (S6)**: in Settings, Display. Dark colors for dashboard, menu and Settings, and lower light everywhere.
- **Dashboard (S3)**: up to six tiles, to choose in Settings and scroll with PREV/NEXT.
- **Favorites (S4)**: menu folder after Quick Notes, to fill in Settings, Device, Favorites; when empty it says so.
- **Aquarium (S7)**: dawn, day, sunset and night with the time of the device.
- **Snow Globe (S9)**: new screensaver, shake it and the snow falls again.

## Daily and Quick Notes

- **Alarm & Timer (D2, D3)**: "Waking up" page. Gentle: light and volume grow over 60 seconds. To stop it: a button, 16 shakes,
  or level for 8 seconds after lifting it. "Try it" tries it at once. If the sensor gives no data, a button stops it.
- **Quick Notes (S10)**: OK while listening opens the reminder, at a chosen time and on chosen days; then the note plays.

## New apps

- **Beacon Reader (L6)**, in Lab: iBeacon, AltBeacon and Eddystone nearby, what they transmit and a rough distance. It only
  listens.
- **Motion Guard (T4)**, in Tools: five seconds to put it down, then a siren for 30 seconds if someone moves it. To stop it,
  hold OK for two seconds. The double click of the red button still powers it off.
- **Ski Slalom (G2)**, in Games: 80 gates, three mistakes, trees to avoid. Forward speeds up, back slows down. Bonus at the
  finish for mistakes left and time.

## Tests on the device

| What | How | Passed if |
|---|---|---|
| Power Save, waking | USB unplugged, display off in an app, then each button | it wakes, right picture, normal sounds |
| Power Save, alarm | alarm in 5 minutes, display off | it rings at the right time |
| Power Save, battery life | one night on battery with Power Save, one without, same Screen Off value | with Power Save it drops less |
| Gentle alarm and shakes | "Try it" with Gentle and Shake, then Level | light and volume grow, it stops only with the task |
| Reminder | note, OK while listening, in two minutes | the note plays |
| Motion Guard | put it down, wait, move it slowly | it sounds; it does not sound by itself in 10 minutes |
| Beacon Reader | near a beacon or a phone that simulates one | right kind and data |
| Ski Slalom | three runs | at least 30 fps, natural tilt direction |
| Night Mode, Aquarium | in the evening | readable colors, suitable light |
