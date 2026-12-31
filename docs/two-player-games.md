# Games for two devices, version 0.38.0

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

## Protocol, version 1

ESP-NOW on channel 1, not encrypted: what travels are moves of a game, and nothing that arrives can command the device. Never
together with Wi-Fi or Bluetooth. **The files in `common/link` and the rules of the games must be the same on both devices**; whoever
changes a message increases `ProtocolVersion`, so that an older firmware says "Another version".

| Bytes | Content |
|---|---|
| 0-1 | `C`, `P` |
| 2 | version |
| 3 | type: 0 Hello, 1 Data, 2 State, 3 Alive, 4 Bye |
| 4 | game: 1 Duel, 2 Sea Battle, 3 Ring Pong, 4 Safe Heist, 5 Pet Visit |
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
| Pet Visit | 1 and the text of the pet, 2 leaves, 3 treat, 4 ball, 5 ball together | |

## Code

- `common/link/link_session`: meeting, order, loss. Test: `tests/link_session_test.cpp`.
- `Hal::startLink()` and companions: `main/hal/hal_link.cpp` (ESP-NOW), `simu/hal/hal_link.cpp` (sockets in a common folder).
- `common/duo_game`: `DuoGameApp` does all that is around a game, `DuoGame` is the game. Only `this_device.h` and `feel.cpp` change
  from a device to another.
- Rules without display or hardware: `duel_rules`, `sea_rules`, `ring_rules`, `visit_rules`, and `safe_rules` of Safe Cracker.
  Test: `tests/duo_games_test.cpp`.
- Two simulators: `tools/simu_duo.sh`; by hand, open two of them: they meet in the folder of the temporary files.

## Tests on the devices

| Test | Passed if |
|---|---|
| First meeting, at one meter | the names appear within a few seconds, OK on both |
| Duel, five games | times that make sense, the same result on both |
| Ring Pong, three games | the ball never jumps back for more than a moment |
| Safe Heist, one game each role | with the eyes closed the right number is felt |
| Walk away during a game | how far it goes; "Waiting for the other", then it goes on |
| Pet Visit, turn a device off while the pet is away | it is at home, on its device, with its food and fun |
| Log `HAL-LINK: started` | internal memory with the radio on: to write in `docs/size.md` |
| Weather after a game | Wi-Fi works again |
