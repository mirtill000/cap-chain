# Settings, version 0.37.0

Reorganized at the request of the user, together with a button to set the clock from the network. Status: compiled, tested with logic
tests and in the simulator; not tried on the device yet.

## Pages

The first menu went from 17 items to 10. Under each name there is its value, kept up to date.

| Section | Item | Inside |
|---|---|---|
| Device | Wi-Fi | Saved networks, Add network, Set up by phone (was Configure Wi-Fi) |
| | Display | Brightness, Night Mode, Rotation |
| | Sound | Volume, Key Sounds |
| | Date & Time | **Sync Now**, Automatic Sync, Time Zone, Set by hand, 24-Hour Clock |
| | Battery | Power Save, Turn off after, Count Steps (0.44.0), Charge, Last standby |
| Personal | Home & Buttons | Dashboard, Favorites, Shortcuts |
| | Standby | Screensaver, Preview, Screen Off, Pocket Lock (were in Display) |
| | Motion | Sensitivity, Inverted flight (only in Motion Test and in the games before), Motion Test |
| System | Update | |
| | Device check | Check-up, LED Test, I2C Scan, Version |

## Sync Now

- Turns Wi-Fi on, asks `pool.ntp.org` for the time and turns it off, also with Automatic Sync off. The line under the name tells what
  happens: Connecting, Asking the time, Done with the time; or No connection, No answer (after 15 seconds), Set up Wi-Fi first.
- Without a time zone it asks to choose one: the clock chip keeps UTC, and the time would be wrong by hours (`docs/reliability.md`).
- Leaving the page stops it. Then the line tells how long ago the network gave the time, since the device was turned on.
- Code: `pages/clock_sync.cpp`, `Hal::requestTimeSync()`; rules in `hal/time_sync.h`, test in `tests/clock_test.cpp`.

## What else changed

- Update, Motion Test and I2C Scan come back to the page from which they were opened, and the first menu keeps its place.
- A setting that is not saved says "Not saved": before, only the log knew.
- A sound tells the new volume when it is confirmed, also with Key Sounds off.
- Version: five presses in a row open the original About page. It starts with the joke of a crash, so it stays hidden.
- No setting was removed, and the saved values do not change: "Go back" to 0.36.1 finds them all.

## Code

A function for each page (`AppSettings::build...()`). `addPage()` adds an item that opens a page, with a function that gives its
value; `keepValue()` does it for any `ActionItem`. The values are read again every 2 seconds and when a page closes: keep them quick.
`change()` edits and saves the settings, `saved()` shows the error.

## Tests on the device

| Test | Passed if |
|---|---|
| Sync Now, after moving the clock by 5 minutes by hand | Done, with the right time; Wi-Fi off afterwards |
| Sync Now without a network nearby | No connection, within 30 seconds |
| Each page once, changing a value and restarting | the values are still there |
| Update, Motion Test, I2C Scan, then the red button | back in the right page |
