# Phase 7

B features, without Home (MQTT / Home Assistant) and without the Tools group, as asked by the user.
Criteria written before the code. "Simulator" means screens and tests on the computer; "Device" what only the physical test can
confirm.

| Feature | Simulator | Device |
|---|---|---|
| Bricks | The ball neither leaves nor crosses the bricks in 1 million steps; each level can be finished | 30 fps from the log |
| Sequence | Sequence repeated right: it grows by one; wrong button: the end | Three distinct notes, matching buttons |
| 2048 | Sum of the tiles preserved, one merge per tile, the end only without moves | One tilt, one move; right direction |
| Wi-Fi Channels | The suggested channel is the least busy among 1, 6 and 11 | Comparison with Wi-Fi Scan |
| Wi-Fi Signal | Chart of the last minute; without a network a clear message | The value drops when moving away |
| Wi-Fi Guard | New access point reported and then approvable; no packet body read for the deauths | 10 minutes without restarts; no alarm in normal conditions |
| BLE Finder | Level and sound follow the power; lost device reported | The level rises when getting closer |
| BLE Trackers | Recognizes the documented formats, ignores the others, survives altered packets | A real tracker away from its owner |
| LAN Devices | Confirmation at the first use on each network; only the connected subnet, 254 addresses at most | Finds router and phone |
| Remotes, `.ir` files | Parsed equal to the encoder of v4l-utils; raw exported and imported again identical; altered files without errors | An imported file controls an appliance; an exported file opens on Flipper Zero |
| Voice Memos | IMA ADPCM WAV read by libsndfile; upload received whole by a local server | 5 minutes without gaps, from the log |
| Remote | Valid report map; one press, one command | Pairing and commands with a phone and a computer |

## Outcome

Everything compiled and seen in the simulator, in `docs/ui/phase7/`. Nothing has been tried on the device: the "Device" column
above is the list of tests to do. The simulator does not test radio, IR, microphone and memory.

Checks on the computer, without errors:

- Games: 1 million steps of Bricks, 20 plays of Sequence, 405 thousand moves of 2048.
- Nine `.ir` protocols equal to the encoder of `ir-ctl` (v4l-utils); Samsung32 is missing in `ir-ctl` and was tested only with
  our own decoding. 3000 raw signals exported and imported again identical; upload and download from the page with Chromium,
  with a test server in place of that of the device.
- Memo decoded by libsndfile into samples identical to ours; file received whole by a local server, sent by the code of the
  simulator. The upload code of the firmware is different and only compiled.
- mDNS answers built with `dnslib`; packets and files altered at random with ASAN and UBSAN for mDNS and trackers.

## Choices and limits

- **Wi-Fi Guard** listens to each channel for a small part of the time: it counts a sample of the disconnection frames, and the
  threshold of 10 a minute is an estimate. Of each packet it reads only the first byte of the header. Trusted access points are
  chosen by hand; new ones with the same name raise the warning even when they are legitimate (mesh).
- **BLE Trackers** recognizes Find My, Find Hub, SmartTag, Tile and the common DULT format. It tells whether the owner is near
  or away only where the format says so; trackers change address and can appear again as new.
- **LAN Devices** asks for confirmation once for each network name and looks at 254 addresses of the subnet at most.
- **Remote** pairs without a code: it accepts a new device only if there is none or after "Pair new". It sends only media keys,
  arrows and F5. The keys stay in NVS, not encrypted; "Forget all" deletes them.
- **Voice Memos** records in memory and saves at the end: cutting the power during the recording loses it. The upload is in
  plain text and only to private IPv4 addresses. IR Copy and Recorder are unchanged.
- The four Bluetooth apps and the Wi-Fi ones never work together. If there is not enough internal memory "Not enough memory"
  appears: the thresholds in `main/hal/hal_ble.cpp` must be corrected with the values of the log.
