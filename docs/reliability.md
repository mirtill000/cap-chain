# Reliability, version 0.33.0

Clock, saved settings and measurements, after an analysis asked by the user. Status: compiled, tested with logic tests and in the
simulator. Nothing has been tried on the device yet.

## Clock

- **Time from the network** (`main/hal/hal_time_sync.cpp`, rules in `time_sync.h`). The switch "Automatic Wi-Fi Time Sync" was in
  the original firmware too, but no code used it. Now the time is asked to `pool.ntp.org` when Wi-Fi is already on for something
  else, at most every 6 hours. Until 0.36.1 nothing turned Wi-Fi on for it; Sync Now does since 0.37.0 (`docs/settings.md`), and the
  menu since 0.40.0.
- **At startup, then once a day** (0.40.0, `main/apps/app_launcher/clock_check.h`, from the firmware of the StopWatch). About 4 seconds
  after the start the menu turns Wi-Fi on, asks for the time and turns it off: 45 seconds at most, and nothing on the screen if it
  fails. Again after 24 hours, or after 6 if it failed. Only with Automatic Sync on, a time zone chosen and a saved network, never with
  the display off. An app that opens stops it, and it starts again in the menu; the forecast of the dashboard keeps its Wi-Fi.
- **Only after a time zone is chosen.** The clock chip keeps UTC. Who left the zone at UTC and set the local time by hand would
  see the clock move by hours: with UTC the network is not asked, and the switch says "Choose the time zone".
- **Daylight saving time:** Settings, Date & Time, Time Zone has 38 cities before the fixed offsets
  (`main/apps/app_settings/time_zones.h`, rules of the tz database). A fixed offset already chosen stays as it is.
- **Alarms** when the clock moves (`alarm_service.cpp`, `real_time.h`):

  | What happens | Alarm |
  |---|---|
  | 02:30 does not exist, in spring | rings at 03:00 |
  | 02:30 comes twice, in autumn | rings the first time only |
  | The network corrects a few seconds or minutes | rings once |
  | The clock is set by hand, or corrected by 2 minutes or more | back: it rings again; forwards: only what was within 10 minutes |
  | The device is off during the change | the power chip is asked for the real seconds left, so it wakes on time |

## Clock with the device off, 0.40.0

The firmware of the StopWatch has two changes to keep the time while off. The Chain Captain has another circuit, so each one was
checked again here. **Nothing of this has been tried on the Chain Captain yet.**

What the [schematic of the C160](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1295/Chain_Captain_V0.6_SCH_PDF_20261104.pdf) (V0.6) says:

| Part | Supply |
|---|---|
| RX8130, pins VDD and VIO | 3V3_L0, the same as the power chip: regulator U10, "Always ON", its enable pin tied to VSYS, so the firmware cannot turn it off |
| RX8130, pin VBAT | only C51, a 10 uF capacitor. No battery |
| Motion sensor | 3V3_L1: regulator U9, turned on by `LDO3V3_EN_PP` of the power chip |
| Processor and the rest | 3V3_L2 |

By this drawing the clock has current while the device is off, as long as the battery is not empty, without any change.

- **Done, INIEN:** at startup bit `0x10` of register `0x1F` of the RX8130 is added, the others stay as they are, and the log says
  `RX8130 backup supply enabled`, `already enabled` or `not enabled`. It lets the chip go over to VBAT. M5Unified 0.3.3 does the same
  for every device with this chip (`src/utility/rtc/RX8130_Class.inl`). If the register cannot be read the startup goes on. Little is
  expected from it here: the capacitor is not charged by the chip.
- **Left out, CHGEN** (bit `0x20`, charge of VBAT): M5Unified asks for it on the StopWatch, not on the Chain Captain
  (`src/utility/RTC_Class.inl`).
- **Left out, `ldoSetPowerHold(true)`** of the power chip. In the library M5PM1 1.0.7 it keeps the LDO on after power off: here that is
  3V3_L1, the motion sensor, not the clock. It would use battery for nothing; how much is not stated by any source read. Neither
  M5Unified nor the original firmware (`50260e6`) uses it here.

**Not known:** whether the device of the user has the circuit of V0.6, and whether the clock really keeps the time: the test below
tells. If it does not, the cause is still to be found.

With the battery completely empty the time is lost in any case: the request at startup corrects it.

## Settings memory

24 KB, also used by Wi-Fi, Bluetooth and the radio. In intense use it could reach about 90%, by estimate, and then nothing more is
saved. The three longest texts moved to the storage (`common/moved_text`, folder `data`): forecast, devices of LAN Devices, trusted
access points of Wi-Fi Guard. They move by themselves the first time they are read. The partitions do not change.

After "Go back" to 0.32.0 these three look empty there: the city stays, LAN Devices shows all as new, Wi-Fi Guard learns again.

## Check-up

Settings, Device check, Check-up (since 0.37.0). Everything is measured when the page opens and nothing leaves the device.

| Section | Content |
|---|---|
| Last start | why it started, and since when |
| Last crash | reason, open app, version and time; kept after turning off. It does not tell the line of code |
| Frames per second | average and slowest picture of the last 5 games played since the start, at least 3 seconds each; since 0.42.0 what takes the time too: `docs/speed.md` |
| Memory | internal: free, lowest since the start, largest block; then PSRAM |
| Storage | settings and files, in percent |
| Battery, Last standby, Clock | level and voltage, last long standby, last time from the network |

Wi-Fi Channels now draws 30 pictures per second instead of as many as possible.

## Tests

- `tests/clock_test.cpp`: zones, real seconds between two local times across the changes, when the network is asked.
- `tests/alarm_service_test.cpp`, `testClockSteps()`: the table of the alarms, except for the device that is off.
- `tests/clock_check_test.cpp`: the request at startup, with a false network: 4 and 45 seconds, 24 and 6 hours, when it is not wanted,
  an app that opens, the forecast.
- Simulator: `CHAIN_CAPTAIN_SIMU_NTP` (time of the network, seconds since 1970), `_TIMEZONE` (a time zone already chosen), `_CLOCK` (time
  at the start) and `CHAIN_CAPTAIN_SIMU_CRASH` (text). Seen in 0.40.0: a wrong clock that corrects itself, no request without a zone,
  without networks or with Automatic Sync off, an app opened meanwhile, Wi-Fi off at the end. Before and after: `docs/ui/reliability/`.

## Tests on the device

| What to do | Expected result |
|---|---|
| Choose the city, set the clock 5 minutes wrong, open Weather | the clock is right within a few seconds; Check-up says "Synced 0 min ago" |
| An alarm 3 minutes later, with the device off | it turns on and rings at the right time |
| Weather, LAN Devices and Wi-Fi Guard after the update | city, forecast and known devices are still there |
| Play three games, then Check-up | 30 or more for each: write the values in `docs/motion-games.md` |
| Check-up after a day of use | write lowest memory and settings in `docs/size.md` |
| Wi-Fi Channels | the bars still move smoothly |
| 0.40.0, on battery: time zone, Sync Now, then Automatic Sync off; off for 10 minutes, on again. Then a whole night | the time is right: the clock works while off |
| 0.40.0: Automatic Sync on again, turn the device off and on, stay in the menu | the time is right within a minute, then Wi-Fi is off |
