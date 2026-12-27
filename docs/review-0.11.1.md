# Code review, 0.11.1

All the code added to the original was read again (HAL, shared modules, apps). No new features.

## Fixed errors

| Where | What happened | Now | Test |
|---|---|---|---|
| Voice Memos | If the microphone stopped answering during a recording, everything was lost and "Too short" appeared | The sound recorded until then is saved, with a warning | Simulator, `CHAIN_CAPTAIN_SIMU_MEMO=broken` |
| Weather | "Change city" during the first update, then the red button: a screen without forecast or message for 15 minutes | The forecast is asked for again | Simulator |
| Simulator | Closed with a memory error when Update restarts | It closes without destroying objects still in use | Random tests |

## Random tests

The simulator was compiled with the checks of the compiler on memory and values (`address,undefined`) and on concurrency
(`thread`). A program pressed random buttons in each app, with Wi-Fi that comes and goes, random movement, missing answers and
old or damaged saved data.

- Memory and values: all apps opened. No errors, apart from the one on closing (above) and the misaligned accesses of M5GFX,
  which is not our code. The tests in `tests/` pass with the same checks.
- Concurrency: no conflicts in our code in the apps that use separate tasks (Remotes, Universal, Weather, QR, Voice Memos, I2C
  Scan). Wi-Fi Channels, Signal, Guard and the BLE search apps were not opened with this check.
- `clang-tidy` on the added apps: no real errors.

The simulator has its own HAL: `main/hal/` was only read again and compiled. Radio, IR, microphone and memory are still to be
tried on the device. To repeat: `tools/simu_monkey.py`.

## Accepted limits

- Remote: if the phone does not receive, sending a key can stop the display for up to 0.2 s.
- Remotes: the red button must be pressed again if it was pressed while a file was being saved.
- A game left with the red button does not update the record: this is intended.
- NVS: about 20 KB usable, shared by all the apps. If it is full the apps say "Not saved"; Weather loses only the last saved
  forecast.

## Proposals

The user chose all the proposals but one: they are in 0.12.0, `docs/phase-9.md`. Left out, only on request: backup and restore
of remotes, networks and records from a local web page.
