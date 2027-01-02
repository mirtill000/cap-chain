# Capitano

**An extended firmware for the M5Stack Chain Captain: about 70 apps and games, in the friendly style of the original one.**

Capitano grows from the [user demo by M5Stack](https://github.com/m5stack/M5Chain-Captain-UserDemo). It keeps its graphics and its apps and adds a
dashboard, daily helpers, remote controls, a laboratory for wireless networks, tools and games, many of them played by tilting the device. Three buttons, no
touch, no account.

![The dashboard, the menu, the Aquarium and Snow Globe screensavers, and Night Mode](docs/ui/readme/home.png)

> This is a personal project, not an official firmware of M5Stack. The pictures come from the simulator, with sample data. Not everything has been tried on the
> real device yet: see [Status](#status).

[Features](#features) · [Buttons](#buttons) · [Hardware](#hardware) · [Build](#build) · [Simulator](#simulator) · [Documents](#documents) · [License](#license)

## Features

### Dashboard and screensavers

- Time, weather, pet, next alarm and the apps of your choice, as tiles on the first screen.
- Favorites, and shortcuts: hold a button to open an app, even from standby.
- **Aquarium**: real waves that answer to the motion sensor, fish that flee when shaken, and the light of the time of day. Then **Snow Globe**, and Night Mode.

### Daily

![Weather, Alarm & Timer, Assistant, Lists and Night Clock](docs/ui/readme/daily.png)

| App | What it does |
|---|---|
| Weather | today and the next days, for the places you choose |
| Alarm & Timer | alarms that turn the device on, gentle or to be shaken off, and timers with a name |
| Assistant | hold OK and speak: answers, lists, notes, alarms and reminders, with Gemini and your own API key |
| Lists | shopping, things to do and notes, also written from the phone |
| Pomodoro, Night Clock | focus by flipping the device, and a dim clock for the night |
| Quick Notes, Voice Memos | three quick recordings with reminders, and longer ones of up to five minutes |
| QR Codes | guest Wi-Fi, contacts and links to scan with a phone |

### Control

![Universal Remote, Quick Keys, Remotes, BLE Remote and IR Analyzer](docs/ui/readme/control.png)

| App | What it does |
|---|---|
| Remotes | copies infrared remotes, gives names to the buttons, runs macros, reads and writes Flipper Zero `.ir` files |
| Quick Keys | your three most used commands on the three buttons |
| Universal Remote | tries the known codes of TVs, audio, projectors, fans, air conditioners and LED lights |
| BLE Remote | music, volume and slides of a phone or a computer |
| IR Copy, IR Analyzer | the original copier, and the protocol and timings of a signal |

### Lab

![Wi-Fi Scan, Wi-Fi Guard, LAN Devices, LAN Ports and BLE Trackers](docs/ui/readme/lab.png)

| App | What it does |
|---|---|
| Wi-Fi Scan, Signal, Channels | networks nearby, the strength while you walk, the quietest channel |
| Wi-Fi Guard | warns about disconnection attacks and about unknown access points with the name of your network |
| LAN Devices, LAN Ports | what is connected to your network, what is new, and which services it offers |
| BLE Scan, BLE Finder | Bluetooth devices nearby, and how close you are to one |
| BLE Trackers, Beacon Reader | Find My, Find Hub, SmartTag and Tile trackers around you; what beacons transmit |

The Lab observes and defends. It has no attacks: no deauthentication, no fake access points, no capture of the traffic of others. LAN Devices and LAN Ports work
only on the network you are connected to, and ask for confirmation the first time.

### Tools

![Tuner, Spectrum, Sound Maker, Stopwatch and Bubble Level](docs/ui/readme/tools.png)

| App | What it does |
|---|---|
| Light, Stopwatch | a lamp with colors and SOS, and laps |
| Bubble Level | level and protractor |
| Motion Guard | a siren when somebody moves the device |
| Tuner, Spectrum, Noise | instruments, frequencies and relative loudness, from the microphone |
| Sound Maker | tones with the hertz you want, white, pink and brown noise, rain, waves, wind and fire to sleep |

### Games

**Motion**: tilt, turn and flick the device. Tiny Planet, Deep Dive, Black Hole, Gone Fishing, Moon Lander, Ski Slalom, Meteor Field, Safe Cracker, Gyro Pong, Lighthouse, Tea Time,
Marble Maze, with a new maze every time and a hard level.

![Tiny Planet, Black Hole, Moon Lander, Lighthouse and Tea Time](docs/ui/readme/games-motion.png)

**Flying**: Flight School, Paper Pilot, Sky Glider, Mail Plane, Final Approach. In the last four you can race the ghost of your best flight.

![Paper Pilot, Sky Glider, Mail Plane, Final Approach and Flight School](docs/ui/readme/games-flying.png)

**Classics**: Snake, Bricks, 2048, Sequence, Reflex, Dice, and Your Turn for coin, draws, teams and turn clock. Then a **Pet** that grows with your steps,
with things to buy for it and three small games, a Daily Challenge and Trophies.

![Snake, Bricks, 2048, Your Turn and Pet](docs/ui/readme/games-classics.png)

**Two Players**: two devices with Capitano play together directly, without a network. Duel, Sea Battle, Liar's Dice, Ring Pong, Sumo, Spy Code and Tug of Worlds
one against the other; Safe Heist, Defuse, Blind Pilot and Pet Visit together. The other one can also be an M5Stack StopWatch with its own Capitano.

![Sea Battle, Tug of Worlds, Liar's Dice, Sumo and Blind Pilot](docs/ui/readme/games-two.png)

### System

- **Settings**: networks, display, sound, city and time from the network, standby, and a Check-up with memory, speed of the games and crashes.
- **Battery**: panel, processor, radio and LEDs rest in standby.
- **Updates**: only signed packages are installed, and the previous version comes back if the new one does not start.
- **Privacy**: Wi-Fi is used when an app needs it. The Assistant sends your voice to Gemini only while you hold OK, after your consent.

## Buttons

| Button | What it does |
|---|---|
| PREV / NEXT | scroll |
| OK | confirm; held on an app in the menu, adds it to Favorites |
| Red button | back to the menu, then to the dashboard |
| PREV, OK or NEXT held on the dashboard or in standby | opens Voice Memos, Assistant or Light, or what you choose in Settings |

## Hardware

M5Stack Chain Captain (C160): ESP32-S3, 16 MB of flash, 8 MB of PSRAM, 240x240 display, motion sensor, clock, infrared, microphone, speaker, 800 mAh battery.

## Build

There are no ready-made packages yet: the firmware is built from the sources, with [ESP-IDF v5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/index.html).

> **Before the first installation make a backup** of the 16 MB of flash: [docs/restore.md](docs/restore.md). Never use the erase option: it deletes signals, recordings
> and settings.

```bash
git clone https://github.com/mirtill000/cap-chain.git
cd cap-chain
python3 ./fetch_repos.py
```

With PlatformIO, via USB-C:

```bash
pio run -t upload
```

With ESP-IDF:

```bash
idf.py build
idf.py flash
```

If you update a copy that you have already built, delete `.pio` and `sdkconfig.capitano` first (with ESP-IDF, `build` and `sdkconfig`).

## Simulator

Most of Capitano also runs on a computer, without the device: [simu/README.md](simu/README.md).

## Status

Work in progress. Every feature is compiled and seen in the simulator, which tests neither radio, infrared, sound nor battery. Only a part has been tried on the
device: the table in [CLAUDE.md](CLAUDE.md#progress) tells which one.

## Documents

| Topic | Document |
|---|---|
| Menu, startup and screensavers | [system.md](docs/system.md) |
| Alarms, timers and turns | [alarm.md](docs/alarm.md), [timers-and-turns.md](docs/timers-and-turns.md) |
| Assistant | [ai-assistant.md](docs/ai-assistant.md) |
| Infrared | [remotes.md](docs/remotes.md), [universal.md](docs/universal.md), [quick-keys-and-meteors.md](docs/quick-keys-and-meteors.md) |
| Lab | [phases-4-6.md](docs/phases-4-6.md), [phase-7.md](docs/phase-7.md), [lan-ports.md](docs/lan-ports.md) |
| Sound Maker | [sound-maker.md](docs/sound-maker.md) |
| Games | [motion-games.md](docs/motion-games.md), [two-player-games.md](docs/two-player-games.md) |
| Settings, battery and speed | [settings.md](docs/settings.md), [battery.md](docs/battery.md), [speed.md](docs/speed.md) |
| Backup and updates | [restore.md](docs/restore.md), [update.md](docs/update.md) |

## License

[MIT](LICENSE), like the original firmware by M5Stack. The codes of Universal Remote come from the
[Unleashed firmware](https://github.com/DarkFlippers/unleashed-firmware) (GPL-3.0): they are not in this repository, the device downloads them when asked. Weather data
by [Open-Meteo](https://open-meteo.com/).
