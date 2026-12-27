# Battery life, version 0.31.0

Requested by the user: use the battery as little as possible. Status: compiled and seen in the simulator, which measures no
current. How much longer the battery lasts can only be told by the device: Settings, Battery, "Last standby" measures it.

## With the display off

- **The panel sleeps.** Until 0.30.1 only its light was off. It wakes in 120 ms, before the light. No picture is sent to it in
  the meantime (`Hal::setDisplayAsleep()`).
- **The green LED near the USB port is off** (0.31.1, requested by the user), on battery and on USB, and comes back with the display.
  It is the status indicator of the power chip: `setLedEnLevel()`, as in the PowerDemo of M5Stack. Its datasheet also lists blinks
  that the chip makes by itself, in download mode for example: whether they obey is to be tried. The red one of the charge is not
  touched.
- **The processor sleeps longer**: slices of 250 ms instead of 90, and no pause of 8 ms between them. They stay at 90 ms while the
  motion sensor is used, for Motion Guard. PREV, OK and NEXT wake it at once, the red button within a slice.
- **The Wi-Fi driver is given back from any app**, not only from the launcher: it prevented the sleep.
- **A radio left on**: after 10 minutes in the dark an app that uses Wi-Fi or Bluetooth is closed, without lighting the display.
  Not Wi-Fi Guard, BLE Trackers, the keys of BLE Remote and Motion Guard while armed, which work in the dark
  (`power_save::keepRunning()`).
- **Power Off**: after one day the device turns itself off, and the red button turns it on. Settings, Battery: Never, 1 hour,
  8 hours, 1 day. Never while an alarm, a reminder or a timer is waiting, nor with those apps.

## With the display on

- **Lower frequency**: 240 MHz to work, 80 MHz while it waits (`CONFIG_PM_ENABLE`). Not less, because the clock of the display
  would change too.
- **Amplifier off after 5 seconds of silence**, on again 10 ms before the next sound.
- **Dashboard and menu on battery**: they turn off after 1 minute plus the time of Screen Off (3 minutes in all with the usual 2),
  not after 5 plus that. The screensaver draws 30 pictures per second at most. On USB nothing changes.

All this happens on battery only, except the panel, the frequency and the amplifier. Power Save, now in Settings, Battery, turns off
the sleep of the processor, the closing of the apps and the shorter times.

## Settings that matter most

The light of the display and the radio take most of the current while the device is used. Lower Brightness, Screen Off at 1 minute
and Night Mode help more than any change in the code.

## Tests on the device

| What to do | Expected result |
|---|---|
| Display off, then each button | right picture and light, without flashes or stripes |
| Ten quick on and off with the display | always a right picture |
| Silence for 10 seconds, then a button | the sound is whole, without a loud pop |
| Voice memo, then play it | normal volume |
| Weather, Update, IR Copy, BLE Remote | they work as before: the frequency changes under them |
| A game | at least 30 fps |
| Alarm in 5 minutes, display off | it rings at the right time |
| Display off, on battery and on USB | the green LED is off, and on again with the display |
| One night on battery | note "Last standby" in Settings, Battery |
| Power Off at 1 hour, no alarms | it turns off; the red button turns it on |

If something is wrong with the display off, turn off Power Save and try again: the answer tells which part to look at.

Simulator: `CHAIN_CAPTAIN_SIMU_REST=1` (on battery), `CHAIN_CAPTAIN_SIMU_SCREEN_OFF=10`, `CHAIN_CAPTAIN_SIMU_SPEED=60` (with the
display off a minute lasts a second).
