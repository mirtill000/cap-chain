# Remotes

Extends IR Copy: remotes with a name, buttons with a name and macros. It is in the Control folder. IR Copy stays identical: its
signals appear in Remotes as the "IR Copy" remote and can be used in macros.

Status: tried on the device; "working" reported by the user, without details on appliances and macros.

## Use

- **New remote**, name, **Add button**, name, then press the button of the original remote towards the Chain Captain.
- OK sends at once; while it is held the signal repeats, useful for the volume.
- **Edit** renames, copies again or deletes. Deleting a button also removes it from the macros.
- **New macro**, **Add step**: each step sends a signal and then waits from 0 to 20 s. The red button interrupts it.

Limits: 12 remotes of 32 buttons, 128 signals in all, 12 macros of 16 steps, names of 16 characters.

## Flipper Zero `.ir` files

**Files, Send and receive** shows a QR code: the phone, on the same network, opens a page served by the device from which to
download each remote or add one. The address contains a random code and the page exists only while the screen is open; the
connection is in plain text inside the local network.

- It imports `raw` and, among the `parsed`, NEC, NECext, NEC42, NEC42ext, Samsung32, SIRC, SIRC15, SIRC20, RC5, RC5X, RC6, Kaseikyo,
  Pioneer, RCA. Other protocols and carriers outside 20-60 kHz are counted as "Not supported".
- The first 32 buttons of a file, as long as there are free places. A `raw` signal longer than 1024 pulses stops at the last
  pause of at least 5 ms; if there is none, it is discarded.
- It exports the messages of known protocols as `parsed` (all of them since 0.35.0), the rest as `raw` with all the durations.
- The timings of the protocols are compared with the encoder of `ir-ctl` (v4l-utils) and with that of the Unleashed firmware
  (`docs/universal.md`).

## Known limits

- Only one block is copied: the capture ends after 12 ms of silence or 512 pulses, as in IR Copy. Air conditioners that use
  several spaced blocks may not work.
- Sony signals (SIRC) get the repetitions they require: three sends every 45 ms.
- Unknown signals always leave at 38 kHz, because the receiver hides the carrier. Known ones leave clean, with their own carrier,
  since 0.35.0: `docs/quick-keys-and-meteors.md`.

## Files

Signals in `ir/slotN.bin`, same format as IR Copy: 0-4 of IR Copy, 16-143 of Remotes. Names and macros in `ir/remotes.dat` (text
with a checksum), previous copy in `remotes.bak`; a damaged file becomes `remotes.bad`. The code is in `main/apps/app_remotes/`;
reads and writes go through `common::Worker`.
