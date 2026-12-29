# Clean infrared, Quick Keys and Meteor Field, version 0.35.0

F1, F2 and F12 of the ideas taken from the Unleashed firmware. The code is written from scratch: Unleashed is GPL-3.0, this project
MIT. Status: compiled, tested with logic tests and in the simulator, which sends no infrared. Nothing has been tried on the device
yet.

## Known protocols in Remotes (F1)

IR Analyzer already recognized 13 protocols, but Remotes sent every copied signal as the receiver had heard it: always at 38 kHz,
with marks and spaces a little wrong. Now `remotes::cleanSignal()` (`main/apps/app_remotes/clean_signal.cpp`) recognizes the message
when it is sent and builds it again.

- **The right carrier:** 36 kHz for RC5 and RC6 (Philips), 40 kHz for Sony and Pioneer, 38 for the others. It could reach farther;
  how much is to be tried.
- **RC5 and RC6 pressed twice** count as two presses: the bit that changes at each press is now changed. While a button is held it
  stays the same after the first repetition.
- **Pioneer** is sent twice, as those appliances want, even if only the first half was copied.
- **Copied, SIRC:** after a copy the screen shows the protocol. Without a name the signal is unknown, and it is sent as it is.
- **Files:** all the known protocols are exported as `parsed`, not only NEC and Samsung. NEC42ext added.
- The saved files do not change: old signals benefit too, and "Go back" to 0.34.0 finds everything. A signal with something else
  after the message is never rebuilt.
- It applies to Remotes, macros, the dashboard and Quick Keys. The IR Copy app stays as in the original firmware.

## Quick Keys (F2), in Control

The three buttons of the device send three actions at once: PREV and NEXT when they go down, OK when it is released. Held, PREV and
NEXT repeat, for the volume.

- Hold OK for the sets: up to six, each with three keys. "Change the keys" chooses signals or macros of Remotes and signals of IR
  Copy. The name of a set is that of its first remote.
- It is an app like the others: it can be a tile of the dashboard, a favorite, or open by holding a button (Settings, Home & Buttons, Shortcuts).
- The keys follow what happens in Remotes: renamed macros stay, deleted signals and macros become "Empty". Without this a new
  signal could take the place of a deleted one.
- Saved in the settings memory as `quick_keys`, less than 400 bytes. Rules in `key_sets.cpp`, test in `tests/key_sets_test.cpp`.

## Meteor Field (F12), in Games, Motion

A ship among drifting rocks; what leaves one side comes back from the other.

- **Tilt to fly:** the ship looks to the side that goes down and pushes more when it goes down more. Level, it drifts and keeps
  looking there. **Hold OK to fire.** PREV and NEXT together pause.
- Large rocks break into two medium ones, those into two small: 10, 20 and 40 points. A cleared wave is worth 50 points times its
  number. Every nine rocks a star appears: 30 points and three shots at a time for 9 seconds.
- Three ships, 180 seconds at most, 2.5 seconds of shield at the start of each ship.
- Medals at 1000, 2500 and 5000 points, chosen with a simulated player (3500 to 5900 points on average, always out of ships after
  about 70 seconds): to correct after real plays. The new game changes the order of Daily Challenge.
- `gfx::fillPolygon()` (`common/gfx/fill_polygon`), moved from the aquarium, draws the shapes with soft edges.

## Tests on the device

| Test | Passed if |
|---|---|
| Remotes with signals already saved | they still control their appliances |
| Copy a button of a Sony or Philips remote | the protocol is shown, and it works from farther than before |
| Philips: the same digit twice in a row | it counts as two |
| Quick Keys: volume with PREV and NEXT, short and held | one step for each press, then it repeats |
| Quick Keys opened by holding a button from standby | the keys can be used at once |
| Delete in Remotes a signal used by a key | the key becomes Empty |
| Meteor Field, three plays | natural direction, at least 30 fps in Check-up also with many rocks |
