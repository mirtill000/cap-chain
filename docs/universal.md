# Universal

Universal remote, in Control. It works like that of the Unleashed firmware for Flipper Zero, with the graphics of Capitano: it sends
all the known codes of a button one after the other until the appliance answers.

## Use

1. The first time **OK** downloads the codes (906 kB, Wi-Fi needed). Then it works without a network.
2. Choose the kind of appliance and the button, and point the device. PREV/NEXT scroll, OK sends.
3. **OK as soon as the appliance answers.** The answer may refer to one of the codes just sent: PREV/NEXT send one at a time to
   find the right one.
4. OK again: **Save** stores it in a remote of Remotes, new or existing; **Send again** repeats it; **Continue** goes on from the
   next code.

The red button goes back one step and stops the sending.

| Kind | Codes | Longest sequence |
|---|---|---|
| TVs | 613 | Power, 295 codes, about 1 minute |
| Audio | 851 | Power, 151, about 30 s |
| Projectors | 302 | Power, 138, about 30 s |
| Fans | 419 | Power, 115, about 35 s |
| Air con | 182 | Cool min, 33, about 10 s |
| LED lights | 488 | Light +, 81, about 20 s |

The durations are calculated from the codes, not measured. Appliances controlled by radio or Bluetooth do not answer.

## Database and license

- The codes are from the Unleashed firmware, licensed under GPL-3.0. They are neither in this repository nor in the firmware: the
  device downloads them from `github.com/DarkFlippers/unleashed-firmware`, at the fixed revision `151f938`, and keeps them in
  `irdb/`. Size and checksum are in `catalog.h`: a damaged file is deleted and downloaded again.
- The code of Capitano is written from scratch; that of Unleashed was used only for comparison.
- Three codes (Power and Timer of Fans, On of LED lights) are misaligned recordings in the database: excluded.

To update the database: new revision in `SourceUrl`, then size and 32 bit FNV-1a of each file.

## Checks

- The 1739 "parsed" codes of the database were compared with the encoder of Unleashed: durations, carrier and repetitions equal
  within 1 µs. All 2855 codes respect the limits of the transmitter (1024 pulses).
- The comparison corrected Remotes too: RC6 is no longer repeated like a Sony signal, RC5X uses the right second start bit,
  Samsung32 has the same timings as the Flipper. Kaseikyo, Pioneer and RCA added; test in `tests/ir_protocol_test.cpp`. RC5X
  signals imported before must be imported again.
- The six files were downloaded from the real addresses, from the development computer, and match the checksums.

| Test on the device | Status |
|---|---|
| Download the codes | to do |
| TV: find Power, save it and use it from Remotes | to do |
| Volume or Mute on a second appliance | to do |
| Air conditioner: Off (long codes) | to do |
| Red button during the sending, then open again | to do |

Simulator: `CHAIN_CAPTAIN_SIMU_IRDB` is the folder with the original files. Screenshots in `docs/ui/universal/`.
