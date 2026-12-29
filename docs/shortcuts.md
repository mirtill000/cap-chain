# Shortcuts

Since 0.29.0, holding a button for about 0.75 seconds opens an app without going through the menu.

| Button held | At first | What happens |
|---|---|---|
| PREV | Voice Memos | it records at once; OK stops and saves |
| OK | Assistant | it listens at once and sends on release; without key or consent it shows the screen that asks for them |
| NEXT | Light | it turns on |

They are changed in Settings, Home & Buttons, Shortcuts: for each button any app or "Nothing". The red button is always Home.

## Where they work

- **Dashboard**: the bar at the bottom fills up with the name of the app. Releasing the button before the end cancels.
- Since 0.36.1 a press comes before the held one in standby: `docs/pocket-lock.md`.
- **In standby** (display off, dimmed or with the screensaver): wherever you are, also inside an app, which closes as with the
  red button. A short press only wakes the display, as before.
- **With the menu or an app in use** they do not work: there, held buttons are already used to scroll, write and speak. In the menu
  OK held on an app adds it to Favorites (0.30.0).

"In standby", at the end of the page, turns them off while the display is off: useful if the buttons get pressed by themselves
in a pocket, because that of Assistant sends what it hears to Gemini.

## Limits

- With the device **powered off** they do not work: only the red button (or the alarm) turns it on.
- A text that was being written when the display turned off is lost, as when leaving with the red button.
- BLE Remote also uses the press that wakes the display: there the shortcuts do not work.
- On the dashboard OK acts on release, no longer on press, because it can become a long one. With "Nothing" on OK it is as
  before.

## Code

- `app_launcher/held_key.h`: the timings (test: `tests/held_key_test.cpp`). `held_apps`: choices saved in `hold_apps`.
- `AppLauncher::_update_hold()` with the launcher open, `onLauncherSleeping()` with another app open.
- An app that wants to begin at once calls `launcher::takeOpenedByHold(getAppInfo().name)` in `onOpen()`. The button that is
  still down gives it no events: `Button::isDown()` or `Hal::anyButtonDown()` tell whether it was released.

## Tests on the device

Everything is compiled and seen in the simulator, not tried on the device yet.

1. From the dashboard: the three buttons, then a button released halfway along the bar.
2. With the display off for a minute, on battery and with Power Save on: the same three.
3. With the display off inside Weather: hold NEXT.
4. Assistant: hold OK, speak, release. Is the start of the sentence heard? Wait for "Listening...".
5. Is the duration right? It is `FireMs` in `held_key.h`.
