# Twelve improvements, version 0.20.0

Chosen by the user among the proposals of `docs/ideas.md`. Status of all of them: compiled and seen in the simulator; to be
tried on the device. Screenshots in `docs/ui/phase10/`. The use of the LED, apart from Light, is only proposed: LED section of
`docs/ideas.md`.

## Tools

- **Stopwatch**: OK starts and stops, NEXT marks a lap, PREV resets it while stopped. Up to 50 laps, the fastest in green and
  the slowest in red. It keeps counting while other apps are used, not after powering off.
- **Light**: PREV/NEXT choose among seven colors, OK switches to SOS and back. Display at full brightness, which returns to the
  previous one on leaving, and LED of the same color, turned off on leaving.
- **Tuner**: nearest note, difference and frequency; green within 5 cents. PREV/NEXT choose the instrument (any note, guitar,
  bass, ukulele, violin), OK the A among 440, 441, 442 and 432 Hz.
- **Spectrum**: 22 bands from 60 Hz to 10 kHz and the strongest frequency. PREV/NEXT show the wave, OK freezes the picture.
- **IMU Bubble Level**: NEXT opens the protractor, PREV goes back to the level, OK sets the zero. It measures the angle between
  any two positions, but not a rotation on the surface of a table, which gravity does not reveal. The original level and its
  hidden game are still there.

Tuner and Spectrum use `Hal::recentSound()`, next to `startSoundMeter()`: the last 2048 samples, never saved. The speaker is off
while they are open, and an alarm closes them to ring.

## Daily

- **Night Clock**: red digits on black and the next alarm. PREV/NEXT choose among five brightness levels, from 1 to 30%; OK
  turns on a warm light for 30 seconds. The digits move every minute. An alarm rings with normal brightness, then the night
  returns. The display stays on: keep it charging.

## Games

- **Trophies**: a medal for each game with a record, also from records already saved. OK opens the game and then comes back
  here.
- **Daily Challenge**: it depends only on the date, so it is the same on all devices. Twenty games in shuffled order before
  one repeats, three easy days, three medium and one hard. Any play of that game counts, also when opened from the folder.
  Skipping a day resets the streak. Since 0.40.0 Beat Tap is no longer one of the games: **the order of the challenges changed**, so a device with an
  older version shows another game for the same day. The streak stays. The old record `rec_beat` stays in the memory of the device, unused.
  Since 0.41.0 Deep Dive is one of the games: the order changed again. Since 0.44.0 Black Hole is one of them too (order changed again, twenty-one
  games). The table is the same as on the StopWatch since its 0.49.0.
- **Flight School**: twelve lessons with Paper Pilot, Sky Glider, Mail Plane and Final Approach, to pass in order; a license
  every four (Student pilot, Pilot, Captain). New plays count, not old records.
- **Beat Tap** (removed in 0.40.0): 32 bars made up each time, from 96 to 120 beats per minute. "Perfect" within 50 ms, "Good" within 120. The bar
  goes down with each mistake. 10000 points at most. It has no pause: OK is one of the three buttons.
- **Tiny Planet**: the game is identical (`planet_rules` has not changed). Next to the title, with NEXT, there are six looks of
  the planet, unlocked by the record: 0, 500, 1000, 1500, 2200 and 3000 km. Moons and rings touch nothing.
- **Gone Fishing and Aquarium**: the species caught live in the screensaver, the larger the catch the larger they are. With
  fewer than five species the rest are the fish from before.

The thresholds of medals, challenges and lessons are in `common/scores/scores.h`. They come from the simulated players of the
tests, except those of Snake, Marble Maze, Reflex, Bricks, Sequence, 2048 and Safe Cracker, which are estimates: to correct by
playing. `scores::gameEnded()` is called at the end of each play; `launcher::openNext()` lets an app open another one.

## Tests

- `sound_test`: 912 sounds from 41 Hz to 1 kHz, with noise and a weak fundamental: largest error 2.3 cents. No note in silence
  or noise. Frequency of Spectrum within 6 Hz.
- `scores_test`: 3000 rounds of challenges without repeats, and the streak of days. `tools_test`: stopwatch also when the
  counter of the device starts over, SOS, angles.
- `beat_rules_test` (removed in 0.40.0): who does not play loses after 12 s; errors up to 100 ms give 6200 points, up to 70 ms 8100, up to 30 ms
  10000.

## Tests on the device

| What to do | Expected result |
|---|---|
| Stopwatch: start, three laps, leave and come back | it keeps counting |
| Light: each color, SOS, leave | LED and display of the same color; on leaving, LED off and previous brightness |
| Tuner: a string already tuned with another tuner | green, difference within 5 cents; `slowest search` in the log, better under 40 ms |
| Spectrum: whistle upwards | the highest band moves to the right |
| Bubble Level, NEXT, OK, then turn by 90° | about 90 degrees |
| Night Clock in the dark | readable without dazzling; an alarm rings and is clearly visible |
| Catch something, then wait for the screensaver | the fish is in the aquarium |
| Tiny Planet, NEXT | the looks unlocked by the record; the game is the one from before |
| Trophies, Daily Challenge, Flight School | OK opens the game, the red button comes back here, a goal that was reached is marked |
