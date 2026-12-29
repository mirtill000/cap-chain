# Pocket Lock, version 0.36.1

The user reported that one press in the pocket was enough to leave the screensaver. Status: compiled, tested with logic tests and in
the simulator; not tried on the device yet.

- Under the screensaver and with the display off, **one press does nothing**, short or long. PREV, OK or NEXT pressed **twice in a
  row** wakes the display. Two different buttons, or two together, do not count.
- **Shortcuts from standby:** press, then press again and hold. Before, a button held by a pocket opened Voice Memos, Assistant or
  Light.
- **The red button does not wake** while the lock is on. Twice in a row it turns the device off, as always: the power chip does it.
- Under the screensaver a single press shows "Press OK twice" for a moment. With the display off nothing lights up.
- Alarms, timers and reminders still answer to one press. BLE Remote keeps its buttons in the dark, as before.
- A display that is only dim, inside an app, still wakes with one press.
- **Settings, Standby, Pocket Lock** turns it off. On at first.
- A button that something keeps pressed no longer keeps the processor awake in standby.

Times, in `main/hal/wake_guard.h`: the first press lasts half a second at most, and the second one comes within 0.6 seconds.

## When the screensaver starts

Checked in the simulator after the same report: after 30 seconds without buttons on the dashboard, in the menu and in the folders,
on USB and on battery, again after waking, and without a network. **Inside an app it does not start**: there the display goes dim
and then off, after the time of Screen Off. Then the display turns off, on battery after 3 minutes with the usual settings, on USB
after 7. With "Off" in Settings, Standby, Screensaver it never starts.

## Tests on the device

| Test | Passed if |
|---|---|
| Dashboard, 30 seconds without touching it | the screensaver starts, on USB and on battery |
| One press under the screensaver | "Press OK twice", and it goes on |
| Display off for 1 and for 10 minutes, on battery: one press, then two | nothing, then it wakes |
| Two presses, ten times, with a normal hand | it wakes ten times: otherwise the times are to be changed |
| Press, then hold NEXT, from standby | Light |
| Half an hour in a pocket | still off, "Last standby" in Settings, Battery as expected |
| An alarm in standby | one press stops it |
