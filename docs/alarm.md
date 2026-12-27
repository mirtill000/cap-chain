# Reliable alarm, version 0.22.0

The user reported that the alarm had not rung. The cause is not established: in the simulator it rang, with the device on.
These fixes cover the possible cases found in the code. Status: "Ok, the alarm works" reported by the user after 0.22.0,
without details: turning on from off, volume at zero and "Missed alarm" are not confirmed one by one. Screenshots in
`docs/ui/alarm/`.

- **Turning on from off:** `Hal::setWakeTimer()` sets the timer of the power chip (M5PM1, "power on" action) to 20 seconds
  after the next alarm, and sets it again every minute. While the device is on it never expires: by then it already points to
  the following one.
- **Alarms that passed while off:** the next one is saved in NVS (`alarm_next`). At power on, it rings if it is no more than
  15 minutes late; after that it is missed. A missed "Once" alarm turns itself off.
- **"Missed alarm":** on the dashboard in place of the date, also after three rings without an answer. The red button, with
  Menu selected, or opening Alarm & Timer clears it.
- **Saving:** leaving the editor with the red button saves the changes, but not a deletion that was not confirmed. For a few
  seconds the top line tells when it will ring.
- **Volume:** the alarm rings at 40% at least, then the chosen volume returns. The timer uses the normal volume.
- **Display:** after 5 minutes without buttons the dashboard and the menu also dim and turn off, with the time of Settings,
  Display, "Screen Off". With "Never" the original behavior remains. The first press only wakes the display. Night Clock
  stays on.

Gentle wake-up, shaking, level and reminders on notes, from 0.24.0: `docs/phase-11.md`.

Snoozes of several alarms, timers and recordings, from 0.28.0: `docs/review-0.28.0.md`.

## Limits

- The M5PM1 manual says that the timer can turn the device on from off, but also that powering off clears its
  configuration. Only the test tells whether this applies to the double click of the red button.
- With an empty battery the device does not turn on. With the display off the processor stays on: how long it lasts has not
  been measured.
- Powering off during the 5 extra minutes, or while it rings, loses them without notice. The timer does not turn the device
  back on.

## Tests on the device

| What to do | Expected result |
|---|---|
| Alarm in 3 minutes, device on | it rings at the right time |
| Alarm in 3 minutes, unplug USB, power off with the double click | it turns on within half a minute of the time and rings |
| As above, with USB plugged in | as above |
| Volume at zero, alarm | it rings; afterwards the volume is zero again |
| Alarm in 2 minutes, power off; if it does not turn on by itself, turn it on after 20 minutes | "Missed alarm" |
| Dashboard left alone for 8 minutes | display off; the first press wakes it and nothing else |

If it does not turn on by itself, the log at startup (`HAL-PWR: turned on by`) tells what turned the device on.
