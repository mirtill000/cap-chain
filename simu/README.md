# Chain Captain Simulator

Desktop simulator for Chain Captain User Demo. It reuses `../main/apps` and
`../main/assets`.

## Build

### Fetch Dependencies

```bash
python3 ./fetch_repos.py
```

### Tool Chains

```bash
sudo apt install build-essential cmake libsdl2-dev
```

### Build

```bash
cmake -S . -B build
cmake --build build -j
```

### Run

```bash
./build/chain_captain_simulator
```

### Keys

| Key | Button |
|---|---|
| A, D | PREV, NEXT |
| E | OK |
| Q | Red button |

| Key | Movement |
|---|---|
| Arrows | Tilt: that side goes down while the key is held |
| Z, X | Turn counterclockwise or clockwise |
| F, V | Flick of the wrist, forward or back |
| U | Hold the device upright, or lay it flat again |
| C | Turn back to the start |

From the first use of a movement key the keyboard replaces the values of the debugger. The movements go through a small
model of the device (`hal/simulated_motion.cpp`) and reach the applications as accelerometer and gyroscope values, with
the signs of the firmware. The debugger page sends its rotation with the opposite signs.

## Two simulators

The games in Games, Two Players need another device: open two simulators on the same computer, and they hear each other through
sockets in a common folder (`CHAIN_CAPTAIN_SIMU_LINK`, at first the one of the temporary files). To give each one its own memory
set `CHAIN_CAPTAIN_SIMU_STORAGE_DIR`. `CHAIN_CAPTAIN_SIMU_LINK_LOSS` (packets lost out of 100) and `_LINK_DELAY` (milliseconds) make the
radio worse. `tools/simu_duo.sh` drives both without a display.

## Debugger

See [debugger/README.md](debugger/README.md).
