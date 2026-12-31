# Games between two Capitanos: proposals

Between the Chain Captain and an M5Stack StopWatch (C152), for which the user is making a port of Capitano. Written on 2026-12-30.
**Done in 0.38.0 on the Chain Captain: W1, W3, W8, W11 and W12** (`docs/two-player-games.md`). **W4 and W7 in 0.39.0.** The others wait
for the user, with a second series, W13 to W24, at the end.

- The StopWatch of the user is **v1.0.1**. The port is `mirtill000/stop-watch`, branch `claude/clever-galileo-ne3f30`: Capitano 0.37.0,
  same rules of the games, not tried on the device yet.
- Checked on 2026-12-30 at commit `e0f7cda`, only read: it builds with ESP-IDF (2834016 bytes, 54.1%), 51 logic tests pass, menu, touch and
  a game seen in the simulator; pins, panel, touch, motor, audio and axes agree with the official M5Stack sources. To correct there:
  dark bands beside Meteor Field when a rock crosses the edge; `tools/release.py` wants a branch `main` that does not exist.
- From its page (<https://docs.m5stack.com/en/core/StopWatch>): ESP32-S3, round 466x466 touch AMOLED, 2 buttons and the power one,
  vibration, BMI270, ES8311, microphone, speaker, RX8130, 450 mAh. **No infrared.** On v1.0.1 the pin marked BAT really is the
  battery; on v1.0 it is a 5 V input.

## Games

| | Game | How it works | Effort |
|---|---|---|---|
| W1 | Duel | wait for the signal, the first to move wins | low |
| W2 | Long Pong | the ball leaves one screen and enters the other, by tilting | medium |
| W3 | Sea Battle | each one sees only their own fleet | medium |
| W4 | Sumo | two marbles in a ring, by tilting | medium |
| W5 | Meteor Duel | Meteor Field for two, in the same field | medium |
| W6 | Submarine | Capitano steers blind, the StopWatch is the sonar and tells the way aloud | medium |
| W7 | Defuse | one has the bomb, the other the manual | medium |
| W8 | Safe Heist | Capitano turns the dial, the right clicks are felt only on the StopWatch | low |
| W9 | Control Tower | Capitano lands, the StopWatch is the radar and draws the route with a finger | medium |
| W10 | Hot & Cold | the strength of the signal tells how close the other one is, roughly | low |
| W11 | Pet Visit | the pet goes to the other device, and comes back | medium |

Rules proposed for those that are missing, not chosen yet:

- **W2 Long Pong:** the two screens are one long field, each player tilts a paddle at the far end; first to five points.
- **W5 Meteor Duel:** rocks give points, hitting the other ship more; three ships, or the points after three minutes.
- **W6 Submarine:** the pilot sees depth, heading and speed, the sonar sees rocks, mines and the exit; three hits and it sinks.
- **W9 Control Tower:** the pilot has only the instruments, the radar draws a route with a finger that becomes an arrow; the landing counts.
- **W10 Hot & Cold:** one device is hidden, the other one warms up with the signal; OK on the hidden one ends the time; then they change.

## How

- ESP-NOW, without a router. Radio on only during a game. Delay and range are to be measured: W4 and W5 depend on them.
- One module, `common/link`, the same on both: finds the other one, pairs once, sends messages, notices when the other one is gone.
  A version of the protocol, so that two different firmwares say so instead of playing badly.
- The rules of the games stay in files without display or hardware, shared; each device draws them. On the round screen there are
  no corners: scores and texts move towards the middle.
- Two simulators that talk to each other, to try the games before the flash.

## Evaluation on the code of the port (commit `e0f7cda`, 2026-12-30)

Read in the sources, not measured on the devices.

- **Delay:** W2, W4 and W5 were said to depend on it. Not W2: the ball is on one device at a time, so only its passage is sent. In W1
  each device measures its own player and sends the result. Only W4 and W5 keep the same moving things on both.
- **Radio:** nobody uses ESP-NOW yet; it is in ESP-IDF 5.5.5, with the signal strength of each message (W10). It must go through
  the Wi-Fi runtime of `hal_wifi.cpp`, or `Hal::rest()` would sleep during a game. The free memory with Wi-Fi on is not known.
- **Messages** have 250 bytes in version 1. All the rocks and shots of W5 need about 300: less precision, two messages, or version 2.
- **Rules:** the same files on both devices, but for one player. W8, W9 and W11 use them almost as they are. W5 has one ship in
  `meteor_rules`: a second one touches most of it.
- **Touch:** the apps get three buttons, not the place of the finger. W9 and the caress of W11 need a new `Hal` function.
- **Vibration:** on or off, always as strong. W8 and W10 must speak with length and rhythm.
- **Fingers:** the picture is 31 mm wide. A 10x10 board has squares of 3 mm, 6x6 of 5 mm: W3 needs a cursor or a small board. A
  finger held on OK hides the middle: in W5 the StopWatch must fire with a button.
- **Battery:** M5Stack measured about 45 mA with the display at half and about 100 mA with Wi-Fi always on and the display off: some
  three hours of games with 450 mAh, as a rough sum.

| | Vote | Why |
|---|---|---|
| W1 Duel | 1st | proves link, pairing and results; physical buttons on both, because the touch screen is slower |
| W2 Long Pong | 2nd | few messages, great to watch |
| W8 Safe Heist | 3rd | rules ready, only possible with two different devices |
| W7 Defuse | 4th | the same seed on both: almost no radio; needs many good riddles |
| W6 Submarine | 5th | the round screen is a sonar; new rules |
| W11 Pet Visit | 6th | the pet is a short text; it must never be lost or doubled if the link breaks |
| W10 Hot & Cold | 7th | easy, but the distance is rough: to try early with the link |
| W9 Control Tower | 8th | nice, after the place of the finger is available |
| W3 Sea Battle | 9th | works, but the board is small |
| W5 Meteor Duel | last | most work, depends on the delay |
| W4 Sumo | last | depends the most on the delay |

A new one, **W12 Ring Pong**: `pong_rules` already has a round field, as the StopWatch. Two paddles on the same ring, each defends its half.
As made, each device decides only its own half, so that it does not depend on the delay.

Order: first flash of the StopWatch; link, W1 and the measure of delay, range and memory; stop. Then W2 and W8; then W7 and W6.

## Second series, 2026-12-31

Proposals only. "Radio" tells how much the game depends on the delay.

| | One against the other | Radio | Effort |
|---|---|---|---|
| W13 | **Liar's Dice:** five hidden dice each, shaken for real. Bids go up until one says "Liar!"; who is wrong loses a die | no | low |
| W14 | **Curling:** stones thrown by tilting, in turns, on the same ice; they push the others away, the nearest to the center count | no | medium |
| W15 | **Trails:** two lines that never stop and leave a wall; who hits one loses. A new map each round | some | medium |
| W16 | **Cannons:** two ships on the waves, angle by tilting, OK held for the strength, wind that changes; in turns | no | medium |
| W17 | **Copycat:** the first one makes a sequence of moves and buttons, the other one repeats it and adds one | no | low |
| W18 | **Tug of War:** a rope between the displays; who keeps the right rhythm pulls, who hurries slips | little | low |

| | Together | Radio | Effort |
|---|---|---|---|
| W19 | **Two Hands Maze:** one marble, one tilts left and right, the other one up and down | some | medium |
| W20 | **Same Mind:** both see the same twelve pictures and choose one without talking; the more they agree, the harder it gets | no | low |
| W21 | **Rowers:** one oar each, down the rapids; straight only if they row together | little | medium |
| W22 | **Ghost House:** one walks in the dark, the other one sees the ghosts but not the walls; out with three keys | little | medium |
| W23 | **Sky Crew:** one flies, the other one keeps fuel, engines and fires in order; they have to talk | little | medium |
| W24 | **Duet:** a rhythm game for two (Beat Tap was removed in 0.40.0), each one has half of the notes; the song sounds right only together | no | medium |

Suggested first: W13 and W20 (quick, no delay), then W14 and W19.
