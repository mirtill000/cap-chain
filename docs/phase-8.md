# Phase 8

C features, plus two requests of the user: Chain IoT hidden from the menu and a dashboard as the first screen.
Criteria written before the code. "Simulator" means screens and tests on the computer; "Device" what only the physical test can
confirm.

| Feature | Simulator | Device |
|---|---|---|
| Pet | Time passes with the app closed too; clock moved back or by years: no value out of range; state saved and read back equal | It is there the next day, hungrier |
| LAN Ports | Its own confirmation at the first use on each network; only addresses of the connected subnet; no data sent | Finds port 80 of the router |
| IR Analyzer | Each protocol of `ir_protocol` recognized with the same address and command, also with timings off by 10% (3% between NEC and Pioneer, which differ only in speed); random signals never taken for known ones | A real remote gives the same result at each press |
| Noise | Doubling the amplitude is 6 dB; the constant component does not count | The value rises when speaking and returns to about 0 in silence |
| I2C Scan | Found, empty and stuck line have different messages | A Grove unit appears with its address |
| Dashboard | It is the first screen; old weather never shown as current; each menu item still reachable | Readable, clear buttons |

## Outcome

Everything compiled and seen in the simulator, version 0.11.0; screenshots in `docs/ui/phase8/` and `docs/ui/dashboard/`.
Nothing has been tried on the device: the "Device" column above is the list of tests to do. The simulator does not test
microphone, IR, Grove port and network: there the data is invented.

Checks on the computer, in `tests/`:

- Pet: hours, days, clock back and forward by years, damaged saved texts.
- IR Analyzer: 13 protocols, 1000 random messages each, with timings altered as a receiver does; 200 thousand random signals,
  none taken for a message.
- Noise: comparison with values calculated by hand.

## Pet and movement, version 0.27.0

Requested by the user. Compiled and seen in the simulator, to be tried on the device. Screenshots in `docs/ui/pet/`. The rules
are in `app_pet/pet_body.*`, without display or sensor, tested by `tests/pet_test.cpp`. The position held when the app opens
counts as level. Without the sensor it is played as before, with the buttons.

| Movement | Effect |
|---|---|
| Tilt to the right or left | it leans over and looks down, past a certain point it slides to the edge; when level it returns to its place |
| Tilt during Play | the ball rolls: the pet chases it and kicks it away for 12 seconds. Each catch gives 2 points of Fun, up to 20. OK ends sooner |
| Rock it, from side to side about once a second | after five swings it falls asleep, if Rest is under 85; otherwise "Not sleepy". The egg warms up with each swing |
| Shake it or turn it fast while flat | it gets dizzy for three seconds, without harm; if it sleeps it wakes up |

Tests on the device: tilt direction, sliding not too easy, rocking without mistakes, shaking; that it does not get dizzy during
normal play.

## Pet, steps and things, version 0.44.0

Requested by the user, from the StopWatch (0.49.0). Compiled and seen in the simulator; **the step counter was never tried on the device**.
Pictures: `docs/ui/new-games/pet-*.png`.

- **Steps**: the motion sensor (BMI270) counts them by itself, with the display off and the processor asleep. `pet_steps.*` reads it every 10
  minutes, when Pet opens and before Power Off. Only once there is a pet, and with Settings, Battery, Count Steps (on at first). The
  gyroscope is off and the accelerometer works at 50 Hz in its saving mode: how much it uses was not measured. What was walked since the last
  reading is lost if the device is turned off with its button.
- **Growth**: 4000 steps are worth one more day of age, twice a day at most. The day of birth moves back, so the saved pet and the
  messages of Pet Visit are the same as before.
- **Stars**: one every 500 steps; from the games at most 10 a day (3 catches, 3 berries or one cup found give one).
- **Shop**: six things to wear (one on the head at a time) and five for the room, from 8 to 120 stars. They are seen on the dashboard too, not in Pet Visit.
- **Games**: Ball as before, Berries (20 seconds, tilt to run under them, a chili stops it) and Cups (five rounds; PREV/NEXT choose the cup, OK
  lifts it). The red button goes back to the room, and from the room it closes.
- Code: `pet_home.*` (stars, steps, things, text `pet_home`) and `pet_games.*`, without hardware, the same files as on the StopWatch, in
  `tests/pet_test.cpp`. Simulator: `CHAIN_CAPTAIN_SIMU_STEPS`.

To try: 200 steps counted by hand against those shown, in the pocket and in the hand; the standby of a night with Count Steps on and off
(Settings, Battery, Last standby); that the games with motion answer as before after the count.

## Dashboard

- It is the first screen, inside the launcher. PREV/NEXT choose among Menu, Weather and Pet, OK opens, and the bar at the
  bottom tells what. In the menu the red button returns to the dashboard (before, to the first item); a closed app returns to
  where it was opened from.
- It never uses the network: it shows the last forecast saved by Weather. The current temperature appears only for two hours;
  then the maximum and minimum of the day, as long as the forecast covers it (three days); then "Update".
- In place of the small time, in the status bar, there is the date.

## Chain IoT

Hidden with 0.11.0 and removed with 0.16.0 to make room, together with the Chain modules, the sending to EzData and MQTT, which
were controlled only from there. The code is in the history: the last commit that has it is `3c70f7d`. See
`docs/optimization.md`.

## Choices and limits

- **Pet** lives by the clock, with the app closed too. It does not get sick or die; after seven days of absence it gets no worse.
- Since 0.26.0 LAN Ports also recognizes the services: `docs/lan-ports.md`. What follows describes 0.11.0.
- **LAN Ports** opens and closes a TCP connection to 28 common ports of a single device, chosen among those found, and sends no
  data. The HAL refuses addresses outside the subnet. The consent is separate from that of LAN Devices. The name next to the
  port is the usual service, not a recognized one.
- **IR Analyzer** gives a name only if the message, encoded again, gives back the same signal. NEC and Pioneer differ only in
  speed, by about a tenth. The carrier cannot be measured and is not shown.
- **Noise** shows dB relative to a moment chosen with OK: the microphone is not calibrated, so there are no absolute values.
  The sound is not kept.
- **I2C Scan** uses the Grove port: yellow wire G6, white G7, 5 V from PMG0 of M5PM1, according to
  <https://docs.m5stack.com/en/chain/Chain_Captain> and to `hal_chain.cpp` of the original. SDA is on yellow by convention; if
  nobody answers it also tries the other way round. It does not supply 5 V when the device is powered from the ports. The name
  of the component is a guess: many use the same address.
