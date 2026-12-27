# Signed updates

The Update app (Settings, System) downloads `capitano.ota` from the latest GitHub release of `mirtill000/cap-chain`. It looks for it
only when Check is pressed, using the Wi-Fi network already saved.

Status: installed on the device and tried in QEMU ESP32-S3 emulation (see below). An update downloaded from a real release and
"Go back" are not confirmed on the device yet.

## Publishing a version

On your own computer, in the copy of the repository with an up-to-date `capitano` branch:

```bash
~/.platformio/penv/bin/python tools/release.py     # Windows: %USERPROFILE%\.platformio\penv\Scripts\python tools\release.py
```

The command checks that the copy is equal to that on GitHub and that the version is not already published, compiles, signs,
publishes the release and verifies that it downloads. It asks for confirmation before creating the key, before publishing the
public key and before publishing the release. If `gh` is not installed it opens the GitHub page, where the file can be dragged.
For a new version first increase `PROJECT_VER` in `CMakeLists.txt` (always `MAJOR.MINOR.PATCH`).

**The first time** it creates the key. The firmware already on the device does not know it: install that version once via USB
with `pio run -t upload`. Update will find it "up to date"; from the next version on it updates by itself.

- The private key stays in `~/.capitano/ota_private.pem`. It must never go into the repository, a chat or the logs; keep a copy
  of it: without it, updates can only arrive via USB.
- Without a public key in the firmware the app shows "Updates are off".

The same steps by hand: `tools/ota.py keygen`, commit and push of `main/hal/ota_public_key.h`, `pio run`,
`tools/ota.py pack .pio/build/capitano/firmware.bin`, then a release that is not a pre-release with `capitano.ota` attached.

## Security

- ECDSA P-256 signature on the header (version, size, SHA-256), verified before reading the rest. Then SHA-256, project name and
  version of the image are checked; only at the end the boot partition changes.
- No secure boot or eFuse: whoever holds the device can always write via USB.
- Only newer versions are installed. Under 30% of battery, without power, the installation does not start.

## Going back to the previous version

- **Automatic:** a new version is confirmed after 15 s of running. If it freezes or turns off before that, the bootloader starts
  the previous one.
- **Manual:** Update, "Go back". Available after the first update installed from the app.
- A flash via USB always writes `ota_0` and makes it active.

## Tests in QEMU

With the real sources `ota_receiver.cpp` and `storage_migration.cpp`, a test app, temporary keys and a local server:

| Test | Outcome |
|---|---|
| Copy of the V0.2 data (6 files, 65 KB) into the new storage | identical files |
| Power cut halfway through the copy | resumed, and identical files |
| Old area empty or unreadable | normal startup, no new attempt |
| Missing release, signature of another key, altered header | refused before writing |
| Altered image, interrupted download, version different from the signed one | startup unchanged |
| Valid update with a long redirect | installed and confirmed |
| Version that crashes at startup | automatic return to the previous one |

Not covered: HTTPS to GitHub, Wi-Fi, real free memory, copy screen.
