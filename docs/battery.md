# Battery life, versions 0.31.0 to 0.32.0

Requested by the user: use the battery as little as possible. Status: compiled and seen in the simulator, which measures no
current. How much longer the battery lasts can only be told by the device: Settings, Battery, "Last standby" measures it.

## With the display off

- **The panel sleeps.** Until 0.30.1 only its light was off. It wakes in 120 ms, before the light. No picture is sent to it in
  the meantime (`Hal::setDisplayAsleep()`).
- **The green LED near the USB port is off** (0.31.1, requested by the user), on battery and on USB, and comes back with the display.
  It is the status indicator of the power chip: `setLedEnLevel()`, as in the PowerDemo of M5Stack. Its datasheet also lists blinks
  that the chip makes by itself, in download mode for example: whether they obey is to be tried. The red one of the charge is not
  touched.
- Since 0.34.0 the colored LED is off too, and both are checked: `docs/timers-and-turns.md`.
- **The processor sleeps longer**: slices of 250 ms instead of 90, and no pause of 8 ms between them. They stay at 90 ms while the
  motion sensor is used, for Motion Guard. PREV, OK and NEXT wake it at once, the red button within a slice (since
  0.36.1 with two presses, and not the red one: `docs/pocket-lock.md`).
- **The Wi-Fi driver is given back from any app**, not only from the launcher: it prevented the sleep.
- **A radio left on**: after 10 minutes in the dark an app that uses Wi-Fi or Bluetooth is closed, without lighting the display.
  Not Wi-Fi Guard, BLE Trackers, the keys of BLE Remote and Motion Guard while armed, which work in the dark
  (`power_save::keepRunning()`).
- **Power Off**: after one day the device turns itself off, and the red button turns it on. Settings, Battery: Never, 1 hour,
  8 hours, 1 day. Never while an alarm, a reminder or a timer is waiting, nor with those apps.

## Deep rest, 0.32.0

After 5 minutes in the dark, on battery with Power Save on, everything that can be off is off (`main/hal/hal_rest.cpp`):

- **Panel and codec without current.** The panel is started again from the beginning when the display wakes, about 0.1 seconds
  later than before; the codec when a sound, an alarm or the volume needs it. Their pins are disconnected while the processor
  sleeps.
- **The power chip and the pin expander sleep** (`setI2cSleepTime(1)`). M5Stack measured 0.66 mA with the power chip awake and
  0.09 mA with it asleep. It needs a second without messages on the bus, so the battery, the source and the clock are read
  every 3 seconds at most: in between the time goes on from the last reading.
- **The processor wakes once per second** instead of four times.
- **The red button takes up to 3 seconds** to wake the display, only in this phase. PREV, OK and NEXT are still immediate, held
  for a shortcut too. An interrupt from the power chip would be faster, but its manual says that the green LED then blinks.
- Never while the motion sensor is read (Motion Guard), nor with a radio, a sound or the infrared on.

Also in 0.32.0: the screensaver is no longer drawn with the display off, the RGB LED at zero has no PWM (M5Stack measured
0.15 mA or more), and the pin expander is no longer asked for interrupts that nobody uses.

Reference: <https://github.com/m5stack/M5Chain-Captain-PowerDemo>, measured by M5Stack on this device, not by us.

## With the display on

- **Half of the light after 15 seconds without buttons** (0.32.0), on battery with Power Save on. The first press gives it back
  and does its work too. Not during a game, nor in the apps that keep the display on (`screen_off::stayOn()`).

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
| On battery, 20 seconds without buttons in the menu, then NEXT | the light goes down, then it is full again and the menu moves |
| A game for one minute on battery | the light does not change |
| Display off for 6 minutes, then OK | right picture and light; the sound of the buttons works |
| The same, then the red button | the display wakes within 3 seconds |
| The same, then PREV held for one second | the shortcut opens |
| Alarm in 8 minutes, display off | it rings at the right time, at the right volume |
| Display off for 6 minutes, then plug USB | nothing strange; the buttons wake it |
| Light app and Settings, LED test | same colors as before |
| One night on battery | note "Last standby" in Settings, Battery |
| Power Off at 1 hour, no alarms | it turns off; the red button turns it on |

If something is wrong with the display off, turn off Power Save and try again: the answer tells which part to look at.

Simulator: `CHAIN_CAPTAIN_SIMU_REST=1` (on battery), `CHAIN_CAPTAIN_SIMU_SCREEN_OFF=10`, `CHAIN_CAPTAIN_SIMU_SPEED=60` (with the
display off a minute lasts a second).

Since 0.44.0, with a pet, the motion sensor stays on to count the steps: the gyroscope off, the accelerometer at 50 Hz in its saving mode.
It keeps its current in standby and in the deep rest too, where only the panel and the codec lose theirs (read in the code, not tried on the
device). It is read every 10 minutes. Its consumption was not measured; Settings, Battery, Count Steps turns it off.
