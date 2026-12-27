# Optimization 0.16.0

Requested by the user: make room for the next games and features, without changing what is seen.
Status: compiled with idf.py and PlatformIO, seen in the simulator, to be tried on the device.

| | 0.15.0 | 0.16.0 |
|---|---|---|
| Firmware | 3828960 bytes (73.0%) | 2340784 bytes (44.6%) |
| Free before 85% | 627488 bytes | 2115664 bytes |
| Static internal RAM | 146575 bytes | 128831 bytes |

## What changed

| Item | How |
|---|---|
| Icons and startup logo | palette plus runs (`GFX_INDEXED_RUNS`): from about 860000 to 98452 bytes, plus the palettes, same pixels |
| Compilation | `CONFIG_COMPILER_OPTIMIZATION_SIZE`; M5GFX, `rotated_picture` and the image reader with `-O2`. Before it was `-Og`, for the debugger |
| Chain IoT, Chain modules, EzData, MQTT | removed: they could not be reached since 0.11.0. The last commit that has them is `e322145` |
| LVGL engine | task, display and timer removed: they ran without drawing. LVGL is left only for the fonts |
| Log | without the locales of the C++ library (`FMT_STATIC_THOUSANDS_SEPARATOR`) |
| Wi-Fi web page | compressed: from 78 to 18 KB |
| Button test page in Settings | removed: no item opened it |
| Wi-Fi Enterprise | off: only for networks with a user name, which Capitano never handled |
| LVGL examples and demos | no longer compiled |

Still there: `PowerSource::Chain` and the power pins of the ports; the full list of certificates, needed by HTTPS and by the
updates; the HAL functions of the original that nobody calls, because the linker already discards them.

The EzData choice saved in NVS by earlier versions is not deleted, only ignored.

## Fixed defects

- A single missed reading of the sensor ended the game with "No motion sensor". Now it takes half a second of silence.

## For those who update

The build options have changed: `python3 ./fetch_repos.py`, then delete `.pio` and `sdkconfig.capitano` (`build` and
`sdkconfig` with idf.py). An `#error` in `main/hal/hal_display.cpp` is a reminder. Nothing changes on the device: same
partitions, same data.

## Checks

- 43 images out of 43 equal, pixel by pixel, to those of 0.15.0.
- 50 screens of 0.15.0 and 0.16.0 compared in the simulator (dashboard, menu, folders, games): identical.
- 17 logic tests, random buttons with the sanitizers.
- Startup in QEMU up to the first request to the hardware.

To try on the device: smoothness, fps of the games (OK held for one second), colors and rotation of the display, Wi-Fi web
page, Universal and Remote.

## If more room were needed

The largest items left: Bluetooth (about 290 KB), Wi-Fi and network (about 350 KB), certificates (70 KB), fonts (80 KB).
