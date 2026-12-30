# Games between two Capitanos: proposals

Between the Chain Captain and an M5Stack StopWatch (C152), for which the user is making a port of Capitano. Written on 2026-12-30.
Nothing is decided and nothing is made: only what the user chooses gets made.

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

## How

- ESP-NOW, without a router. Radio on only during a game. Delay and range are to be measured: W2, W4 and W5 depend on them.
- One module, `common/link`, the same on both: finds the other one, pairs once, sends messages, notices when the other one is gone.
  A version of the protocol, so that two different firmwares say so instead of playing badly.
- The rules of the games stay in files without display or hardware, shared; each device draws them. On the round screen there are
  no corners: scores and texts move towards the middle.
- Two simulators that talk to each other, to try the games before the flash.

Suggested order: link and W1, then a stop to measure the delay; W8; W2 and W5 if the delay is low enough; W6 and W11.
