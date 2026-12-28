# Timers with a name, Your Turn and LEDs, version 0.34.0

Asked by the user: M15 and M25 of the proposals, then "all the LEDs off in standby". Status: compiled, tested with logic tests and
in the simulator. Nothing has been tried on the device yet.

## Timers (Alarm & Timer)

- Up to **five at once**, each with a name: Timer, Pasta, Eggs, Rice, Oven, Pizza, Tea, Coffee, Laundry, Break, Parking. The
  names and their usual minutes are `TimerKinds` in `main/apps/app_alarms/alarm_rules.h`; new ones go at the end, because the
  settings keep their position.
- "New timer", what for, how long, OK. The last name and the last minutes of each name are remembered: OK three times repeats it.
- The timers that are running come first in the list, with the time left. On the page of one: OK pauses, arrows add or remove a
  minute, arrows while paused clear it.
- When one ends it rings above any app and shows its name. If more end together, they ring one after the other, the first to end
  first. An arrow gives 5 more minutes with the same name.
- Assistant: "a timer of 9 minutes for the pasta" gives the name too, and PREV undoes only the timers of that sentence.
- Limit, as before: turning the device off loses the timers. While they run Power Off waits.
- `alarms::Timers` in `alarm_rules.h`. "Go back" to 0.33.0 keeps the alarms and the minutes of the timer without a name.

## Your Turn (Games, Classics)

| Item | What it does |
|---|---|
| Flip a coin | OK or a shake; counts heads and tails until it is closed |
| Pick a player | the light runs around 2-8 players and stops on one, all equally likely each time |
| Make teams | 2-4 teams, whose sizes differ by one at most |
| Turn clock | a color for each player, from 15 seconds to 5 minutes or without a limit |

- Turn clock: OK passes the turn, PREV goes back after a wrong press, NEXT pauses and shows the time used by each player. The last
  five seconds tick; at the end it sounds five times at most and waits for OK. The display stays on, up to 10 minutes for a turn.
- The coin is a picture (`main/assets/images/coin/`): the head of a whale and its tail. Its two sides take 74 KB of PSRAM while the
  page is open.
- The players are numbers with a color. Players, teams and time are remembered.
- Rules in `main/apps/app_your_turn/turn_rules.cpp`, tested in `tests/turn_rules_test.cpp`. The shake is `common/motion/shake.h`,
  used by Dice too.

## LEDs in standby

Standby is the display off. `main/hal/hal_rgb.cpp`:

- **The colored LED** was left as the app had put it, for example by the LED test of Settings. Now it is off in standby whatever
  the app asks, and its color comes back with the display.
- **The green LED near the USB port** was turned off with a single message, without looking at the answer. Now the chip is read
  back, up to three times, then again every few seconds of standby. If it was on, the log says `the status LED was on in standby`.
- Both are turned off before Power Off too.
- An alarm, a timer or Motion Guard that sounds lights the display: it is no longer standby, and the LEDs can turn on.
- **The red LED of the charge** is driven by the charger, not by the firmware: with the cable it stays on while it charges. The
  only way to turn it off would be to stop charging.

## Tests on the device

| Test | Passed if |
|---|---|
| Pasta 1 min and Eggs 2 min, then open a game | both ring, each with its name |
| A timer of 6 minutes on battery, display off | it rings on time |
| Two timers, pause and clear one | the other goes on |
| Shake during Flip a coin and Pick a player | one flip per shake, no false ones while pressing OK |
| Turn clock of 15 s, volume at 40% | ticks and end are heard, the display stays on |
| Standby on battery, 10 minutes, in the dark | no LED on, not even a blink |
| Settings, LED test with a color on, then standby | the LED turns off, and comes back with the display |
| Standby with the cable | only the red one of the charge, until it is full |
