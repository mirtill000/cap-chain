#!/usr/bin/env python3
"""Press random buttons in one app of the simulator, to find crashes.

Usage (from the repository root, with pyzmq, mss and pillow installed):
    xvfb-run -a .venv/bin/python tools/simu_monkey.py FOLDER APP [SECONDS] [SEED]

FOLDER is how many times PREV is pressed in the menu (0 Quick Notes, 1 Settings, 2 Games, 3 Tools, 4 Lab, 5 Control, 6 Daily) and
APP how many times NEXT is pressed in the folder. The same seed gives the same buttons.

SIMU_BINARY selects a build with -fsanitize=address,undefined or -fsanitize=thread in CMAKE_C_FLAGS,
CMAKE_CXX_FLAGS and CMAKE_EXE_LINKER_FLAGS. Their reports are printed at the end, without those of the simulated display.
"""
from __future__ import annotations

import os
import random
import re
import sys
import tempfile
import time
from pathlib import Path

import zmq

from simu_shot import Simulator

REPORT = re.compile(r"runtime error|ERROR: AddressSanitizer|SUMMARY: ThreadSanitizer")
# The display of the simulator, and its window.
IGNORED = re.compile(r"M5GFX|libgallium|misaligned")


def change_status(simulator: Simulator, wifi: str) -> None:
    simulator.send("status", {"level": 60, "voltage_mv": 3950, "input_voltage_mv": 5000, "power_source": "type_c",
                              "charging": False, "charging_enabled": True, "wifi_signal": wifi})


def change_movement(simulator: Simulator, rng: random.Random) -> None:
    movement = {f"accel_{axis}": rng.uniform(-2, 2) for axis in "xyz"}
    movement.update({f"gyro_{axis}": rng.uniform(-500, 500) for axis in "xyz"})
    simulator.send("imu", movement)


def open_app(simulator: Simulator, folder: int, app: int) -> None:
    for _ in range(8):
        simulator.press("home", 0.06)
    simulator.press("ok")
    time.sleep(1.2)
    for _ in range(folder):
        simulator.press("prev")
        time.sleep(0.3)
    simulator.press("ok")
    time.sleep(0.7)
    if folder > 0:
        for _ in range(app):
            simulator.press("next")
            time.sleep(0.3)
        simulator.press("ok")
        time.sleep(0.3)


def play(simulator: Simulator, rng: random.Random, end: float) -> None:
    while time.time() < end and simulator.alive():
        choice = rng.random()
        if choice < 0.40:
            simulator.press("ok", rng.choice([0.03, 0.06, 1.2]))
        elif choice < 0.90:
            simulator.press(rng.choice(["prev", "next"]), rng.choice([0.03, 0.05, 0.7]))
        elif choice < 0.92:
            simulator.press("home", 0.06)
        elif choice < 0.95:
            change_status(simulator, rng.choice(["high", "off", "low", "failed"]))
        elif choice < 0.98:
            change_movement(simulator, rng)
        else:
            time.sleep(rng.uniform(0.2, 2.5))


def main() -> None:
    folder, app = int(sys.argv[1]), int(sys.argv[2])
    seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 40.0
    seed = int(sys.argv[4]) if len(sys.argv) > 4 else 1
    rng = random.Random(seed)
    # stdbuf is loaded before the checks of the compiler.
    os.environ["ASAN_OPTIONS"] = "verify_asan_link_order=0:detect_leaks=0"
    with tempfile.TemporaryDirectory() as storage:
        simulator = Simulator(storage)
        end = time.time() + seconds
        try:
            time.sleep(2)
            while time.time() < end and simulator.alive():
                open_app(simulator, folder, app)
                change_status(simulator, "high")
                play(simulator, rng, min(end, time.time() + 15))
        except zmq.Again:
            print("no answer from the simulator")
        code = simulator.process.poll()
        # Without the end of the program, which destroys objects still in use.
        simulator.process.kill()
        simulator.close()
        lines = (Path(storage) / "simulator.log").read_text(errors="replace").splitlines()
    reports = [line for line in lines if REPORT.search(line) and not IGNORED.search(line)]
    print("\n".join(sorted(set(reports))))
    opened = [line.rsplit("[", 1)[-1].split("]")[0] for line in lines if line.endswith("on open")]
    print("opened:", ", ".join(name for name in opened if name != "Launcher"))
    # Update restarts the device: the simulator only ends.
    restarted = any("restart requested" in line for line in lines)
    if reports or (code is not None and not (code == 0 and restarted)):
        print(f"exit code {code}\n" + "\n".join(lines[-5:]))
        sys.exit(1)


if __name__ == "__main__":
    main()
