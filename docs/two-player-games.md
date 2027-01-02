# Games for two devices, version 0.41.0

Two Capitanos that play together without a network: Chain Captain and StopWatch, or two equal ones. In Games, **Two Players**.
Status: compiled, tested with logic tests and between two simulators, Captain and StopWatch too, also with packets lost and late. **Tried on the two
devices by the user**: "it all works very well", only Ring Pong is slightly slow, accepted; no measurements. How they were chosen: `docs/two-devices.md`.

## Use

1. Open the same game on both devices and press OK to search.
2. The first time each one shows the name of the other ("StopWatch 4F2A", from its address): **OK on both**. Then they know each other,
   in all the games.
3. The instruction, OK, and the game begins when both are ready. After the result, "Again" is accepted on the other side.

If the other one is silent for a second the game waits; after 10 seconds, or if it leaves, both are told. Home closes the game.

Since 0.38.1, once the two are together **Home asks first: "Leave the game?"**. The choice is on Stay: NEXT and OK to leave; OK, Home again, or 10 seconds
without an answer to go on. Meanwhile the game is paused on both, and the other one reads "The other one paused". Picture:
`docs/ui/two-players/leave.png`. Compiled and seen between two simulators.

| Game | What it is | Hands |
|---|---|---|
| **Duel** (W1) | press at the star, not before and not at the duck; the first to three points | any button |
| **Sea Battle** (W3) | 7x7 sea, ships of 4, 3, 2 and 2 that never touch; who hits shoots again | arrows for another fleet; column, OK, row, OK |
| **Ring Pong** (W12) | a round field, everyone defends the nearer half; the first to five points | turn the device |
| **Safe Heist** (W8) | one turns the dial of Safe Cracker without hints, the other one feels the clicks and says stop | turn, OK; OK says stop |
| **Pet Visit** (W11) | the pet goes to the other device; treats and ball, better together | arrows and OK |

- **Duel:** each device measures its own player from when its display shows the star. The radio only carries the results.
- **Ring Pong:** each device decides only what happens in its half and tells the other one: a slow radio delays a ball, never takes
  it away. The paddles shrink and the ball speeds up while a rally lasts.
- **Safe Heist:** who has a motor listens; two equal devices take turns. Without a motor the clicks are light, rings and sound.
- **Pet Visit:** the pet at home stays saved, and gets what happens to the copy that travels. When the link breaks everybody is at
  home: nothing is lost or doubled. An egg can only host.

## Sumo and Defuse, 0.39.0

Compiled, tested with logic tests and between two simulators, also with 10% of the packets lost and 60 ms late. **Not tried on the devices.**
Pictures: `docs/ui/two-players/sumo.png`, `defuse.png` (the bomb, and the manual that the other one reads).

| Game | What it is | Hands |
|---|---|---|
| **Sumo** (W4) | two marbles on a table that shrinks: push the other one out; the first to three points | tilt; OK is a dash, again after 2.5 seconds |
| **Defuse** (W7) | together: one has the bomb, the other one its manual, and they talk; then they change | arrows and OK |

- **Sumo:** everyone is below, in blue. Both devices move everything, so the own marble answers at once; only the host decides who
  falls. The host waits before its own push as long as that of the guest travels, measured during the game: without this, with a slow radio, the host
  won 166 games of 200; now 109, and 114 without delay. The dash goes where the hand tilts, or to the other marble if it is flat. The gold ring means that it is ready.
- **Defuse:** bomb and manual come from the same seed, another one each game: the manual cannot be learned. 150 seconds, three parts;
  after each defused bomb one more part, up to six, and 20 seconds more. A mistake costs 10 seconds, the third one explodes.
  - Wires: the first true rule of four tells which one of the five to cut.
  - Symbols: one row only of the manual has all four; they are pressed in its order.
  - Lights: a sequence of colors, a button for each. A mistake starts it again.
  - Dial: a letter and how many lamps are lit tell the number.

## Spy Code, 0.44.0

Made for the StopWatch (0.49.0, `9eff6dd`): rules and messages are the same files. Compiled, tested with logic tests, between two Captains and
between a Captain and a StopWatch in both roles, also with 30% of the packets lost. **Not tried on the devices.** Pictures: `docs/ui/two-players/spy-code.png`,
and `spy-code-with-stopwatch.png`.

- Both hide four numbers from 1 to 6, also twice, in 45 seconds. Then both try at the same time to open the code of the other one: eight tries, 60
  seconds each. A full dot for each number in its place, a ring for each one that is elsewhere.
- PREV and NEXT change the number, OK goes to the next place; on "Hide" or "Try" OK sends. The dots of the other one are at the right.
- Who opens with fewer tries wins; with the same tries, who took less time.

## Blind Pilot, Liar's Dice and Tug of Worlds, 0.41.0

Made for the StopWatch (0.44.0, `58df2fa`) and brought here: rules and messages are the same files, a Captain and a StopWatch play together.
Compiled, tested with logic tests and in the simulators (Checks, below). **Not tried on the devices.** Pictures in `docs/ui/two-players/`:
`blind-pilot.png`, `liars-dice.png`, `tug-of-worlds.png`, and `new-games-with-stopwatch.png`.

| Game | What it is | Hands |
|---|---|---|
| **Blind Pilot** | together: one steers a submarine without seeing the mines, the other one has the chart and talks; then they change | the pilot tilts; any button of the other one lights up the sea |
| **Liar's Dice** | say how many dice of a face there are in all, always more, or call the lie; the first to three points | shake or OK to roll; PREV and NEXT through what can be said, OK |
| **Tug of Worlds** | grow with the small worlds until the other planet can be eaten; the first to two points | tilt; any button is a dash |

- **Blind Pilot:** 90 seconds, three chests and then the port at the top. Three mines sink the submarine. The pilot sees only the water
  that goes by; the edge, the sound and the light tell that a mine is near, not on which side. Who has the chart can light up the sea around the submarine twice,
  for a second and a half. Each time they arrive there are two more mines, and from the second level some of them move. Everything can
  always be reached: tested on 2400 seas. Only the pilot moves things; the other device is told. The time is written on the water, under everything.
- **Liar's Dice:** five dice each. A one counts as any face, so nobody says ones. Who is wrong gives a point, loses a die and begins. The
  dice come from the same seed on both: no message carries them. "Liar!" comes before the least that can be said.
- **Tug of Worlds:** bouts of 75 seconds at most; in the last 45 the space closes. Gray worlds with a red edge are larger: they take away
  12%. The other one can be eaten when it is 12% smaller, and both are told. A dash costs 6%. When the time is up the larger one wins. Both
  devices know where every world is from the seed and the clock; each one decides only for its own planet, also whether it was eaten, and the host
  gives the points. The square shows about as much space as the round glass: 90 units to the sides, 127 to the corners, against 98.

## Protocol, version 1

ESP-NOW on channel 1, not encrypted: what travels are moves of a game, and nothing that arrives can command the device. Never
together with Wi-Fi or Bluetooth. **The files in `common/link` and the rules of the games must be the same on both devices**; whoever
changes a message increases `ProtocolVersion`, so that an older firmware says "Another version".

| Bytes | Content |
|---|---|
| 0-1 | `C`, `P` |
| 2 | version |
| 3 | type: 0 Hello, 1 Data, 2 State, 3 Alive, 4 Bye |
| 4 | game: 1 Duel, 2 Sea Battle, 3 Ring Pong, 4 Safe Heist, 5 Pet Visit, 6 Sumo, 7 Defuse, 8 Blind Pilot, 9 Liar's Dice, 10 Tug of Worlds, 11 Spy Code |
| 5 | bit 0: this player said yes |
| 6-9 | number of the sender, another one each time, little endian |
| 10-13 | number of the receiver, 0 before it is known |
| 14 | sequence, for Data and State |
| 15 | last Data received |
| 16- | Hello: device (1 Captain, 2 StopWatch), motor. Data: 0 and round for "ready", 1 and the message of the game. State: of the game |

- Hello goes to everyone, 5 times a second. Data is sent again every 50 ms until it is answered: once and in order. State can be
  lost, and the last one counts. The host is the lower address; the seed comes from the two numbers.

- Data 2, then 1 or 0 (since 0.38.1): paused, or going on. The version of the protocol is still 1: who does not know this message ignores
  it and goes on playing, while the one that asked stands still.

| Game | Data | State |
|---|---|---|
| Duel | draw, milliseconds (2 bytes; 65534 too early, 65533 none) | |
| Sea Battle | 1 ready; 2, cell; 3, cell, mark, ship cell, length, down | |
| Ring Pong | 1, x, y, landing, speed (each 2 bytes, 1/50); 2, balls missed | angle of the paddle |
| Safe Heist | 1, events of `safe_rules.h`, safes, score (2 bytes); 2 stop | clicks, nearness, on the number, alarm, found, seconds |
| Sumo | 1, bout, push of the dash (x, y, each 1/100); 2, bout, 1 if the host fell, points of the host, of the guest | host: bout, seconds (2 bytes, 1/20), its marble and the other one (x, y 1/50, speeds 1/20, each 2 bytes), its push, step, round trip (1/10 of a step); guest: bout, push, last step of the host |
| Defuse | 1, events of `defuse_rules.h`, parts done, mistakes, tenths of a second left (2 bytes) | parts done, mistakes, tenths left (2 bytes) |
| Blind Pilot | 1 light; 2 what happened: event, mines gone (3 bytes), chests, hull, time | pilot: place, speed, time, every 3 steps |
| Liar's Dice | 1 hand, count, face; 2 hand, liar | none |
| Tug of Worlds | 1 bout, world, its number, when the next one comes; 2 bout, dash; 3 bout, I was eaten; 4 bout, host won, eaten | both: bout, time, place, speed, radius, every 2 steps |
| Spy Code | 1, the four numbers of the own code; 2, try (from 1), its four numbers, time so far (2 bytes, tenths of a second) | none: each one checks the tries on its own device |
| Pet Visit | 1 and the text of the pet, 2 leaves, 3 treat, 4 ball, 5 ball together | |

## Code

- `common/link/link_session`: meeting, order, loss. Test: `tests/link_session_test.cpp`.
- `Hal::startLink()` and companions: `main/hal/hal_link.cpp` (ESP-NOW), `simu/hal/hal_link.cpp` (sockets in a common folder).
- `common/duo_game`: `DuoGameApp` does all that is around a game, `DuoGame` is the game. Only `this_device.h` and `feel.cpp` change
  from a device to another.
- Rules without display or hardware: `duel_rules`, `sea_rules`, `ring_rules`, `visit_rules`, `sumo_rules`, `defuse_rules`, `pilot_rules`, `liars_rules`, `tug_rules`, `spy_rules`, and
  `safe_rules` of Safe Cracker. Tests: `tests/duo_games_test.cpp`, `tests/pilot_rules_test.cpp`.
- Two simulators: `tools/simu_duo.sh`; `DUO_RANDOM=NUMBER` repeats the same game; by hand, open two of them: they meet in the folder of the temporary files.

## Checks in the simulator, 0.41.0

On 2027-01-01, this version with the StopWatch at `58df2fa`. A temporary log on both sides wrote places, points and dice. "Worse radio": 10% of
the packets lost and 60 ms late. The Captain was the host in one play and the guest in another one, for each row with the StopWatch.

| | Captain and StopWatch, perfect radio | Captain and StopWatch, worse radio | Two Captains, worse radio, AddressSanitizer |
|---|---|---|---|
| Blind Pilot | a round to its result and the next one with the roles exchanged; mines, chests, hull and lights the same, the submarine within 1 unit | the same | the same |
| Liar's Dice | whole matches; dice, bids and points always the same | hands and points always the same | the same |
| Tug of Worlds | bouts to 2 points; points always the same, worlds within 0.2 units, planets within 12 | the same, planets within 22: what they move in the delay | a match to its result |

AddressSanitizer found only the known alignment warnings of M5GFX, also with the edge of the space whose center is out of the screen. The
radio of the devices, the fps and the light are not tested by the simulator.

## Tests on the devices

| Test | Passed if |
|---|---|
| First meeting, at one meter | the names appear within a few seconds, OK on both |
| Duel, five games | times that make sense, the same result on both |
| Ring Pong, three games | the ball never jumps back for more than a moment |
| Safe Heist, one game each role | with the eyes closed the right number is felt |
| Sumo, three games, then with the roles of host and guest exchanged | the marbles never jump, nobody wins because of the device; the tilt is right |
| Defuse, two bombs, one each role | the manual can be read aloud, the time is right |
| Blind Pilot, two rounds, one each role | the chart is readable; the pilot understands from sound and light that a mine is near |
| Liar's Dice, a match | the shake rolls the dice once; the dice shown at the end are the same on both |
| Spy Code, two games | both see the same result; the dots are understood without reading; 60 seconds for a try are enough |
| Tug of Worlds, three matches | the planets never jump, both agree on who was eaten; at least 30 fps |
| Walk away during a game | how far it goes; "Waiting for the other", then it goes on |
| Pet Visit, turn a device off while the pet is away | it is at home, on its device, with its food and fun |
| Log `HAL-LINK: started` | internal memory with the radio on: to write in `docs/size.md` |
| Weather after a game | Wi-Fi works again |

### Frames per second on the device

Reported by the user on 2027-01-01, from Check-up. Goal: 30 on average.

| Game | Average | Slowest picture |
|---|---|---|
| Liar's Dice | 41 | 104 ms |
| Blind Pilot | 39 | 169 ms |
| Tug of Worlds | 35 | 118 ms |
| Ring Pong | 32 | 112 ms |

All over the goal on average, but the slow pictures are noticed. What was done in 0.42.0, and what to measure: `docs/speed.md`.
