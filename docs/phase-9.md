# Improvements of 0.12.0

Chosen by the user among the proposals of `docs/review-0.11.1.md`. The criteria are written before the code.

| Feature | Criterion in the simulator | To try on the device |
|---|---|---|
| Version of Capitano in Settings, System | the "Capitano x.y.z" item under the original version | version equal to the installed one |
| 2048 resumes the game | leave halfway and open again: same grid and points; after "Game over" it starts from zero; damaged saved text = new game | power off and on between the two |
| LAN Devices marks the new ones | first search: no "New"; one more device at the next search: "New"; at the third it no longer is | a phone never connected before |
| Display that turns off in the apps | it dims at half of the chosen time and turns off at the end; the first press only wakes it; games in progress, recordings and measurements keep it on | real brightness, consumption |
| Weather from the dashboard | staying on Weather for a second updates an old forecast; without a network a short message; on leaving Wi-Fi turns off | real network |
| Tile of choice | Settings, Dashboard: Pet, a macro or an app; OK on the macro sends it and stays there; macro renamed or deleted = consistent tile | real IR sending |
| Alarm and timer | it rings over any app, which then resumes where it was; "5 min more"; on the chosen days; a change of the time does not make it ring | volume, real time |
| Signed release | `tools/release.py` with fake commands: it stops if something is missing and asks before publishing | the user runs it, then Update |

All features are compiled and seen in the simulator (`docs/ui/phase9/`); none has been tried on the device.

## How to use them

- **Display:** Settings, Display, "Screen Off": from 1 to 10 minutes or Never, 2 minutes at first. In Remote the press that
  wakes the display is also sent.
- **Dashboard:** the right tile is chosen in Settings, Dashboard. Staying on Weather for a second updates the forecast, if it
  is more than 30 minutes old.
- **Alarm & Timer** (Daily): up to 5 alarms, once, every day, on weekdays or at the weekend, and a timer of up to 99 minutes.
  When it rings, OK or the red button stops it, the arrows postpone it by 5 minutes. Without an answer it stops after 2
  minutes; the alarm tries again after 5 minutes, three times in all.
- **2048:** a game left with the red button is there when the app opens again.
- **LAN Devices:** remembers up to 48 devices per network, on 4 networks. A phone with a changing private address can appear
  again as "New".

## Limits

- Since 0.22.0 the alarm tries to turn the device on: see `docs/alarm.md`, for volume and display too. The timer and the 5
  extra minutes are lost when powering off, the alarms are not.
- During a recording or the installation of an update the alarm waits for the end; Noise closes instead.
- If the delay is over 10 minutes, or if the time is changed, that time the alarm does not ring.
- The volume of the timer is that of Settings: at zero it can only be seen. With mute alone it rings anyway, like Pomodoro.

## Checks

- Firmware compiled with ESP-IDF and with PlatformIO, `dependencies.lock` unchanged, 11 tests out of 11.
- Random buttons for about 70 seconds in 18 runs, with checks on memory and values (`address,undefined`), alarms that go off and
  a display that turns off: no errors, apart from the misaligned accesses of M5GFX. The concurrency check (`thread`) was not
  repeated.
- `tools/release.py` tried with fake compilation, `gh` and repository: refusals, confirmations and publishing. The path without
  `gh`, from the GitHub page, and a real publication have not been tried.
