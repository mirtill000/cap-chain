# Games with the motion sensor

Twelve games, one at a time, each with prototype, simulator, graphics and sounds, tests, measurements in `docs/size.md` and a
commit.
**Stops for the test on the device:** after the shared modules and after games 1, 4, 8, 9 and 12. At each test the user is asked
for an opinion on sensitivity, delay, readability and fun, and corrections come before going on.
Games 9 to 12 were made together at the request of the user ("go on with the last games"): the stop after 9 was joined to the
final one.
Stop also if the firmware goes over 85% of the partition or a game stays under 30 fps.

| # | Game | Status |
|---|---|---|
| - | Shared modules and Motion Test | tried on the device: "works very well" reported by the user, without measurements |
| 1 | Safe Cracker | tried on the device: "works well" reported by the user, without fps or details |
| 2 | Gyro Pong | tried on the device: "All ok. Perfect", without details or fps |
| 3 | Lighthouse | tried on the device: "All ok. Perfect", without details or fps |
| 4 | Tea Time | tried on the device: "All ok. Perfect", without details or fps |
| 5 | Sand Art | compiled and seen in the simulator; **removed in 0.40.0** at the request of the user |
| 6 | Tiny Planet | compiled and seen in the simulator |
| 7 | Gone Fishing | compiled and seen in the simulator |
| 8 | Moon Lander | compiled and seen in the simulator |
| 9 | Final Approach | compiled and seen in the simulator |
| 10 | Paper Pilot | compiled and seen in the simulator |
| 11 | Sky Glider | compiled and seen in the simulator |
| 12 | Mail Plane | compiled and seen in the simulator |
| 13 | Deep Dive (0.41.0), from the StopWatch | compiled and seen in the simulator |
| 14 | Black Hole (0.44.0), from the StopWatch | compiled and seen in the simulator |

## Rules of the twelve games

- Flow: title with record, animated one-line instruction, calibration, play, result, "Again".
- OK is the action, PREV/NEXT are secondary, the red button is Home. OK held for 1 s pauses; in Moon Lander and Gone Fishing the
  pause is PREV+NEXT. Plays from 1 to 3 minutes, record in NVS only at the end of a play.
- Logic with a fixed step of 60 Hz, separate from the drawing, without LVGL, M5GFX or HAL, with tests in `tests/`. No allocation
  during a play. Goal: 30 fps measured on the device.
- The engine of Snake and of the other games (`common/game`) has 10 ms steps and the pause with OK: for the twelve games the new
  flow is in `common/motion_game`, written with Safe Cracker, without changing the existing one.
- In the flying games: an option to invert the pitch (`motion::loadInvertedPitch`).

## How to add a game

A `motion_game::MotionGame` class (`start`, `step` at 60 Hz, `draw`, `drawHint`) and a `motion_game::MotionGameApp` app, as in
`app_safe_cracker`. Title, instruction, calibration, pause, result, record and fps are shared. The rules are in a file without
LVGL, M5GFX or HAL, tested in `tests/`.

- Memory is taken in the constructor of the game. Still parts are drawn once into a sprite and copied.
- `Controls::ok` arrives on press, `okTapped` on release: use the second one if the pause with OK held must not count as an
  action. With `GameInfo::pauseWithArrows` the pause is PREV+NEXT and OK can be held.
- A game without points leaves `recordKey` empty and puts the line under the title in `caption`. With `resting()` it lets the
  display turn off when nothing happens.
- `titlePages()` and `drawTitlePage()` add pages next to the title, with PREV/NEXT. `save()` arrives at the end of a play and on
  closing: it is the place for other data in NVS.
- After an interruption, such as an alarm, the game pauses by itself.
- `motion_game/random.h`: repeatable random numbers for the rules and their tests.
- `motion_game/drawing`: texts, sprites, points on a circle, soft dots between the pixels and the turning device, for the instructions.
- To rotate a sprite use `common/rotated_picture`: `pushRotateZoomWithAA` of M5GFX is wrong in the simulator.

## 1. Safe Cracker

The device is the knob: the dial turns with it, while the mark, the number and the lights stay upright.

- Three numbers in alternating directions, shown by the arrow and the dots. The click is higher near the number, and only in the
  right direction. The bars and the golden ring say the same thing, to play without sound.
- OK confirms the number. A mistake or turning too fast raises the alarm on the edge; when it is full, the play ends.
- Plays of 150 seconds. Each safe is worth 100 points times its position, plus up to 100 if the alarm is low.
- Each safe is harder: less tolerance (from 9 to 4.5 degrees), a more sensitive alarm (from 100 to 50 degrees per second), a
  closer hint. The numbers are within 108 degrees of the upright position; between two safes one goes back there.

## 2. Gyro Pong

The paddle stays still at the bottom of the screen and moves by turning the device. The field turns the other way, so the player
sees it standing still.

- The wall closes the upper 148 degrees. The ball starts from the center and alternates between paddle and wall, so it always
  arrives within 100 degrees of the bottom and never farther than one can turn in time.
- The side of the paddle that hits changes the direction: it is for aiming at the star. A hit is 10 points, a star 30.
- Three balls, 180 seconds at most. At each hit the ball speeds up by 3.5% (from 125 to 380 pixels per second) and the paddle
  narrows (from 50 to 28 degrees); a lost ball slows it down.
- For the first six hits a light dot on the edge shows where it will arrive.

## 3. Lighthouse

The lighthouse is in the center and its light always points to the top of the screen. Sea, coast and boats stand still for the
player, who turns the device to aim the light.

- Narrow beam (18 degrees): it reaches the end of the sea and lights a boat in 0.45 s. Wide beam (60 degrees): it reaches two
  thirds, takes 0.8 s, but catches the convoys of three boats close together. OK switches between them, on release.
- The boats arrive within 100 degrees of the top. The golden ring shows how much light they have seen; without light it empties
  in 6 seconds. The steamer is slower but wants twice the light, and announces itself with its horn.
- Boat 10 points, steamer 20, plus up to 10 if it is still far from the rocks. Three wrecks or 120 seconds.
- In 95 seconds the boats go from 8 to 19 pixels per second and from one every 4 seconds to one every 1.7.

## 4. Tea Time

The cup slides along a path by tilting the device. The tea is a damped spring moved by the changes of speed of the cup: at
constant speed it is still, at jerks it leans and over the rim it spills.

- With a full cup very little is enough; the more tea is lost, the higher the rim is. Bumps against the edge of the path move the
  tea too.
- On arrival one earns the percentage of tea left, from 1 to 100, and a new cup starts. An empty cup is worth nothing.
- 120 seconds in all; during the delivery the time stops. The path gets longer, narrower and more curved up to the eighth cup.
- Who plays slowly gets to about 700 points, who runs without care to almost zero: measured with the simulated players of
  `tests/tea_rules_test.cpp`.

## 5. Sand Art (removed in 0.40.0)

A square of 120 x 120 cells where sand of eight colors falls. There are no points and no end.

- The sand follows real gravity, not the calibrated tilt: when the device turns it falls towards the bottom of the room, and the
  stream starts from the highest side. When flat the sand stays still and the text "Stand it up" explains it.
- OK opens and closes the stream, on release. PREV and NEXT change color and show the palette for 1.4 seconds. OK held for a
  second pauses.
- A flick erases everything. It takes more force than in the other games (420 degrees per second), because the device is often
  turned to guide the sand.
- The drawing is not saved. When the sand is still the display can turn off.

## 6. Tiny Planet

The planet stays in the center and attracts what is smaller than itself; as it grows, everything else seems to shrink.

- Small worlds smile, big ones have a dark edge and an angry face: the difference is not only in the color. Bumping into a big one
  takes away 10% of the radius, then the planet blinks and for a while cannot be hit.
- OK strongly attracts what is near for a second. The circle at the top left is full when it can be done again.
- 120 seconds; it ends sooner if the planet gets too small. The score is the diameter in kilometers.
- Simulated players (`tests/planet_rules_test.cpp`): still 100 km, careful 2350, careful and with OK 3820.

## 7. Gone Fishing

- A flick casts: the stronger it is, the farther the line goes (from 7 to 24 meters) and the bigger and stronger the fish are.
- The float moves a little as a feint; when a fish bites it sinks, with a sound and an exclamation mark. Another flick, within
  0.8-1.4 seconds, hooks the fish. Moving before that makes it flee.
- OK held reels in the line. When the fish pulls one must let go: the tension bar and the sound rise, and at the top the line
  breaks.
- Eight invented fish, from 10 to 150 points plus up to half for the size. The album, with the largest size of each, is next to
  the title (NEXT) and is in NVS (`fish_album`), written only if it changes.
- 140 seconds, stopped while looking at the catch. PREV+NEXT together pause.
- Simulated players: short casts 250 points, long ones 770; who never releases OK, almost zero.

## 8. Moon Lander

- Tilting turns the module, OK held fires the engine. The terrain is new at each descent, two screens wide, and the view follows
  the module; the arrows at the sides point to the pads outside the screen.
- Three pads: the narrower they are, the more they are worth (x1, x2, x3). The "Speed" and "Angle" lights, with a check mark or a
  cross, tell whether the landing would succeed at that moment (30 pixels per second, 14 degrees).
- Points for softness, attitude, center of the pad and fuel left. After a crash the reason is shown.
- Three modules, 130 seconds, stopped while reading the result. Over six landings gravity and initial speed grow and fuel
  decreases. PREV+NEXT together pause.

## Flight: direction of the pitch

In games 9, 10 and 11 PREV/NEXT, on the instruction screen, choose "Pull: nose up" (pulling towards oneself the nose rises, as in
an airplane) or "Pull: nose down". The choice applies to all three and to Motion Test. In the code: `GameInfo::pitchOption` and
`Controls::noseUp()`.

## 9. Final Approach

A single landing, about 70 seconds, seen from the cockpit.

- Tilt to turn and for the nose, PREV/NEXT for the power (six levels), OK for the flaps, on release. The flaps slow down and lower
  the stall speed from 14 to 11.
- The small circle shows where the airplane is really going, wind included: just bring it onto the runway. At the top the arrow of
  the wind and "On path", "High" or "Low" relative to a 4 degree descent; next to the runway the four lights say the same.
- The side wind changes at each play (from 0.8 to 5.5 meters per second, with gusts that fade near the ground).
- Mark out of 100: softness 35, center 25, touchdown point 20, speed 10, drift 10; up to 20% more with strong wind. A from 90, B
  from 75, C from 55, then D. Over 3.4 meters per second, with the wings not level or off the runway, E and zero points.

## 10. Paper Pilot

A paper airplane seen from the side, without an engine. The distance counts.

- A flick to throw it (or OK); then only the nose. Going down it gains speed, going up it loses it; under 9 meters per second it
  sinks quickly, under 6 it stalls.
- The light columns with arrows up lift, the gray ones with arrows down push down. It pays to go slowly in the first and fast in
  the second.
- The columns thin out up to 1800 meters. The play ends on the ground or after 180 seconds.
- Simulated players (`tests/paper_rules_test.cpp`): device still 240 m, constant speed 570, who uses the currents 910, record
  1190.

## 11. Sky Glider

A glider seen from behind, rings to fly through and a time that recharges at each ring.

- It starts with 22 seconds; a ring gives from 4.8 to 2.7, less and less, so sooner or later they run out (180 at most).
- From 10 to 20 points for precision; near the center it is "Perfect", and "Perfect" in a row give more. A missed ring is skipped
  and gives no time.
- OK speeds up for 1.6 seconds, then recharges in 5. An arrow points to the ring if it is outside the screen.
- After three rings the side wind comes, and changes every three: the lines in the sky and the arrow at the bottom show it.
- Simulated players: careful 1035 points, careful and with OK 1130, who ignores the wind 420.

## 12. Mail Plane

The island seen from above, all on the screen. Seven houses in ever new places.

- Tilting right and left turns, forward speeds up, towards oneself slows down. OK drops a parcel, which comes down by parachute
  for 1.2 seconds: it keeps a little more than half of the speed of the airplane and follows all the wind.
- Deliver to the houses with the letter, before the circle closes. On the roof from 10 to 20 points, plus 2 for each delivery in a
  row; in the garden 5; elsewhere nothing.
- For the first three deliveries a red target shows where the parcel would fall. The wind starts after 18 seconds and changes every
  18, stronger and stronger: the windsock at the bottom left shows it.
- 120 seconds; at first one house waits, then two, then three together. Near the edge the airplane turns back by itself.

## 13. Deep Dive

A submarine in a dark cave, made for the StopWatch (0.44.0) and brought here in 0.41.0. `dive_rules` is the same file on both; the
drawing is for the square display. Pictures: `docs/ui/motion/deep_dive.png`.

- Tilt to move, OK for the sonar: the sound goes away as a ring, and the cave shows itself where it passes, for about three seconds. It can
  be used again after 1.2 seconds. OK held is the pause, and does not use the sonar.
- Pearls shine in the dark, 25 points each. The fish have a light as gold as a pearl: only the sonar tells them apart. But they hear it, from
  105 pixels, and come to where it was. They wake up by themselves when the submarine is at 46.
- The air lasts 60 seconds. Bubbles give 12, only the sonar finds them; a wall costs 3, a bite 8. Going down the cave is narrower, with more fish.
- Score: a point for each metre, and the pearls. Simulated players (`tests/dive_rules_test.cpp`): 199 still, 475 without sonar, 730 with it
  every 2.5 seconds, 696 always. Medals at 300, 700 and 1200: to be seen with real players.
- To try on the device: the tilt, whether the dark is readable outdoors, whether the walls seem to tremble, and the fps (goal 30).

## 14. Black Hole

Since 0.44.0, compiled and seen in the simulator; made for the StopWatch (0.49.0), `hole_rules` is the same file on both. A hole under a
city seen from above: what fits falls in, and the hole gets larger. 90 seconds, and each clock that falls in gives 6 more. Eleven kinds of
things, from traffic cones to towers; the small ones are pulled from one meter around. Tilt moves the hole. The players of
`tests/hole_rules_test.cpp` make 273 (beginner), 2186 (usual) and 3678 points (good). Record `rec_hole`, medals at 400, 1500 and 3000.
Pictures: `docs/ui/new-games/black-hole*.png`.

To try: the frames of Check-up when the hole is large, and if 90 seconds are enough to reach the towers.

## Ghost of the flying games

Since 0.44.0, compiled and seen in the simulator: Paper Pilot, Sky Glider, Mail Plane and Final Approach remember the best flight. From
the title NEXT goes to "Race your ghost": the same sky as that time, with that plane in it and the difference in points at the top (not in Final
Approach, where points come only at the landing). The title itself always gives a new sky, and a better flight there takes the place of the
ghost. The best flight is that since 0.44.0: the older records have no way to follow. Pictures: `docs/ui/new-games/ghost-*.png`.

- `common/flight/ghost_track.*`: a place every 0.2 seconds, 920 at most, 10 bytes each, without hardware (`tests/ghost_track_test.cpp`).
- `common/flight/ghost_game.*`: `GhostGame` keeps, reads and writes it, in `ghosts/NAME.txt` of the storage (10 KB at most), in its own task.
- A game gives `beginFlight()` to its rules as seed and calls `follow()` at each step. The same seed must give the same sky: in Sky Glider
  the wind has its own random numbers, because the rings that are missed changed those of the next ones.

To try: that the plane of the best flight is easy to tell from the own one, outdoors too; the frames of Sky Glider and Final Approach in a race.

## Shared modules

| Module | Content |
|---|---|
| `common/motion/motion_input` | tilt, angle and rotation speed, flick, calibration |
| `common/motion/motion_sensor` | reads the sensor, applies the rotation of the display and the saved sensitivity |
| `common/motion/axis_check` | guided check of axes, signs and units |
| `common/flight/flight_model` | speed, altitude, roll, pitch, wind, stall and optional flaps |
| `common/flight/camera`, `flight_view` | pseudo-3D view in solid colors |
| `common/particles` | particles in a fixed number |
| `audio::play_effect` | synthesized sounds with glides and noise, 6 together at most |

- Axes, seen on the screen: x to the right, y down, z towards the viewer. The acceleration is in g and points to the highest side;
  the rotation is in degrees per second with the right-hand rule, so clockwise z is negative.
- The sensitivity changes tilt and flick, never the rotation angle, which stays the real one.
- The angle is reset with `resetAngle()` at each round. When flat it can drift; beyond about 30 degrees from flat gravity corrects
  the errors.
- With the device upright, turning it around the vertical axis does not change gravity: right and left are controlled by rotating
  it like a steering wheel.
- The web debugger of the simulator sends the gyroscope with signs opposite to those of the firmware. To be corrected when the
  check on the device has confirmed the signs.
- Marble Maze and 2048 now follow the rotation of the display chosen in Settings.

## Tests on the computer

```bash
cmake -S tests -B tests/build && cmake --build tests/build -j && ctest --test-dir tests/build --output-on-failure
```

## Test 1: Motion Test (Settings, Motion)

PREV/NEXT change page. At the top right there are the frames per second.

| Page | What to do | Expected result |
|---|---|---|
| Tilt | hold still, OK, tilt | the ball goes to the lower side; it returns to the center |
| Turn | OK, turn by 90 degrees while flat and come back; leave it still for a minute; repeat upright | 90 and then 0, with an error of a few degrees |
| Flick | ten flicks forward and back | ten counts, right direction, none extra |
| Flight | fly for a minute | at least 30 fps, controls in the right direction |
| Check | follow the four instructions | "All good" |
| Values | leave it still on a table | z near 1.00, the rest near 0 |
| Sensitivity | try the three levels | choose the favorite |

Repeat Tilt and Check with the display rotated by 90 degrees. From the log: lines `Motion Test` and `HAL-MEMORY`.

## Test 2: Safe Cracker (Games)

| What to do | Expected result |
|---|---|
| Open three safes, flat and then upright | the mark stays at the top in the room, the number under it is the chosen one |
| Turn slowly and then fast | distinct clicks; the alarm rises only when fast |
| Play with the volume at zero | bars and golden ring are enough |
| Hold OK for a second | pause, without a wrong attempt; next to it the fps, at least 30 |
| Finish a play and open again | record saved |

Opinion asked on sensitivity, delay, readability and fun. In particular: are 100 degrees per second too few or too many for the
alarm? Can the numbers be read while turning?

## Test 3: after Tea Time

Write down the fps of each game: OK held for a second shows them in the pause.

| Game | What to do | Expected result |
|---|---|---|
| Gyro Pong | turn during the play | wall and star stay still relative to the room |
| Gyro Pong | follow the ball and hit with both sides | one arrives in time, the direction changes |
| Lighthouse | aim at a distant boat, then at a convoy with the wide beam | the light goes where expected, OK changes at once |
| Lighthouse | turn far to the left and to the right | the boats at the sides are reached without effort |
| Tea Time | tilt slowly in every direction | the cup goes to the lowest side |
| Tea Time | tilt with a jerk | the tea spills on the side opposite to the jerk |

## Test 4: after Moon Lander

The tests of Sand Art were removed with the game in 0.40.0.

Write down the fps of each game: OK held for a second in Tiny Planet, PREV+NEXT together in Gone Fishing and Moon
Lander.

| Game | What to do | Expected result |
|---|---|---|
| Tiny Planet | tilt in every direction, use OK | the planet goes where it is tilted; small and big are told apart at once |
| Gone Fishing | cast softly and hard | the distance changes |
| Gone Fishing | wait, hook, reel in | the gesture does not start by itself during the wait; the sound of the bite is heard |
| Gone Fishing | leave and open again, NEXT on the title | the album remembers the fish |
| Moon Lander | land on x1 and then on x3 | tilting is precise, the arrows help, the lights can be read |
| All | pause with the buttons shown | no unwanted action |

Opinion asked for each one on sensitivity, delay, readability and fun.

## Test 5: flying games

Write down the fps: OK held for a second shows them in the pause of all four.

| Game | What to do | Expected result |
|---|---|---|
| Final Approach, Paper Pilot, Sky Glider | try both directions of the nose | the choice stays when opening again |
| Final Approach | bring the small circle onto the runway, level off under 7 meters | one lands in two or three attempts |
| Final Approach | change power and flaps | no unwanted action, readable instruments |
| Paper Pilot | throw softly and hard, then follow the light columns | the difference is visible, the flight gets longer |
| Sky Glider | fly through at least ten rings | the distance of the rings is clear, the wind is noticeable |
| Mail Plane | deliver with and without wind | one learns to drop earlier, the windsock can be read |

### Frames per second on the device

Reported by the user on 2027-01-01; version of the firmware not told, and maybe from the StopWatch, that has the same numbers in its documents. Goal: 30 on average.

| Game | Average | Slowest picture | |
|---|---|---|---|
| Marble Maze | 55 | 20 ms | passed |
| Mail Plane | 41 | 67 ms | passed; one slow picture, cause not known |
| Paper Pilot | 36 | 31 ms | passed |
| Final Approach | 34 | 33 ms | passed, with little margin |
| Sky Glider | **26** | 50 ms | **under the goal** |

Where the time of drawing goes in Sky Glider, measured on a computer with a pilot that flies by itself (only the proportions count):
rings 33%, glider 25%, trees and fields 18%, top bar 13%, sky and ground 7%, wind 4%. In the slowest picture, with a ring very near,
the rings are more than half. Rings and glider are made of wide lines: M5GFX computes the distance of each pixel, one by one. So
trees and fields are not the first thing to reduce. Done in 0.42.0 with the other changes of `docs/speed.md`: to be measured again.
