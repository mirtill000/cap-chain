# Sound Maker, version 0.36.0

Asked by the user: tones with a chosen frequency, ultrasound if the hardware can, white noise, pink noise and sounds to sleep. In
Tools. Status: compiled, tested with logic tests and in the simulator. Nobody has heard it on the device yet.

| Sound | What it is |
|---|---|
| Tone | 20 to 18000 Hz: sine, triangle, square, saw |
| Ultrasound | 18 to 22 kHz, always a sine |
| White noise, Pink noise, Brown noise | from the brightest to the deepest |
| Rain, Waves, Wind, Fire | calculated while they play, so they never repeat |
| Sweep | from 100 Hz to 18 kHz in 10 seconds, to try the speaker |

## Use

- OK plays and stops. The arrows change the hertz of a tone, or the volume of the others. OK held opens the options.
- **Hertz:** "Write the hertz" asks for them a digit at a time. The arrows go by notes, 1, 10 or 100 Hz; held, they go faster. The
  name of the nearest note is in the corner.
- **To sleep:** the sound goes on with the display off, and stops after 30 minutes at first: never, 15, 30, 45, 60, 90 minutes or 8
  hours. In the last 20 seconds it goes down slowly.
- A tone that nobody touches stops after 10 minutes.
- An alarm, a timer or a reminder silences the sound, then gives it back.
- Leaving with the red button stops it: only one app is open at a time.

## Limits

- **Ultrasound:** the firmware sends 48000 samples per second to the codec, so nothing above 24 kHz can exist, and 22 kHz is the
  safe limit. The codec accepts it (`es8311.c`); M5Stack gives no curve of the speaker, which could be much weaker up there. The
  microphone of Capitano cannot check it: Spectrum ends at 10 kHz. A spectrum app on a phone usually sees up to about 20 kHz.
- The speaker is small: under about 200-300 Hz tones, brown noise and waves will be weak. To be heard on the device.
- The sound keeps the processor and the amplifier on: the battery lasts less than in standby. How much is to be measured.
- Volume: the one of the app is a part of the one in Settings.

## Code

- `main/apps/app_sound_maker/synth.cpp`: all the sounds, without hardware. `synth_test FOLDER` writes 20 seconds of each one as raw
  samples (16 bit, 22050 Hz; 48000 for Tone, Ultrasound and Sweep), to listen to them on a computer.
- `audio::set_source()` (`common/audio/source.h`): a sound without an end, calculated by the task of the audio.
  `audio::pause_source()` silences it. `audio::quiet()` is false meanwhile, so the device does not rest.
- `audio::use_sample_rate()`: whoever changes it gives `audio::UsualSampleRate` back, because notes and memos are played at that one.

## Tests on the device

| Test | Passed if |
|---|---|
| Tone at 440 Hz, seen by Tuner of another device or a phone | 440 Hz, without clicks when it changes |
| Written hertz: 1234 | the phone sees 1234 Hz |
| Sweep | no sudden holes; note from where to where it is heard |
| Ultrasound at 18, 19, 20, 21, 22 kHz with a spectrum app | which ones are seen |
| Tone, then a noise, then the menu sounds | the usual pitch, no loud click at the change |
| Rain, display off, on battery, 30 minutes | no gaps, it fades and stops; then standby as usual |
| A timer that ends during Waves | it is heard well, then the waves come back |
