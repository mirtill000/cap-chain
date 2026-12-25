#!/usr/bin/env python3
"""Back up the whole Chain Captain flash. Read-only: nothing is written to the device.

    python3 -m pip install esptool==4.14.0
    python3 tools/backup_flash.py --port PORT --output FOLDER

The dump holds saved Wi-Fi passwords: keep it private and out of the repository.
"""
from __future__ import annotations

import argparse
import hashlib
import struct
import subprocess
import sys
from datetime import datetime
from pathlib import Path

FLASH_SIZE = 16 * 1024 * 1024
TABLE_OFFSET = 0x8000
TABLE_SIZE = 0xC00
# User data in the V0.2 layout and in the 16 MB one. Capitano keeps the data of both.
KNOWN_DATA = (
    {"nvs": (0x9000, 0x6000), "storage": (0x590000, 0x270000)},
    {"nvs": (0x9000, 0x6000), "storage": (0xA20000, 0x5E0000)},
)
ROOT = Path(__file__).resolve().parent.parent


def partitions(image: bytes) -> dict[str, tuple[int, int]]:
    table = {}
    for position in range(TABLE_OFFSET, TABLE_OFFSET + TABLE_SIZE, 32):
        magic, _, _, offset, size, label = struct.unpack("<HBBII16s", image[position:position + 28])
        if magic != 0x50AA:
            break
        table[label.rstrip(b"\0").decode("ascii", "replace")] = (offset, size)
    return table


def check(path: Path) -> bool:
    image = path.read_bytes()
    digest = hashlib.sha256(image).hexdigest()
    print(f"\nFile:    {path}\nBytes:   {len(image)} (expected {FLASH_SIZE})\nSHA-256: {digest}")
    if len(image) != FLASH_SIZE:
        print("ERROR: wrong size, this is not a valid backup")
        return False
    if image[0] != 0xE9:
        print("ERROR: no ESP32-S3 bootloader at offset 0, this is not a valid backup")
        return False
    table = partitions(image)
    if not table:
        print("ERROR: no partition table at 0x8000, this is not a valid backup")
        return False
    print("Partitions:")
    for label, (offset, size) in table.items():
        print(f"  {label:<10} 0x{offset:06X}  0x{size:06X}")
    if not any(all(table.get(label) == place for label, place in layout.items()) for layout in KNOWN_DATA):
        print("WARNING: unknown data layout: flashing Capitano would lose the saved data")
    path.with_name(path.name + ".sha256").write_text(f"{digest}  {path.name}\n", encoding="ascii")
    print("Backup OK")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--port", help="serial port, such as /dev/ttyACM0, /dev/cu.usbmodem1101 or COM5")
    source.add_argument("--check", type=Path, metavar="FILE", help="only check an existing backup")
    parser.add_argument("--output", type=Path, default=Path.home() / "capitano-backup")
    args = parser.parse_args()

    if args.check:
        return 0 if check(args.check) else 1

    output = args.output.resolve()
    if (ROOT / ".git").exists() and (output == ROOT or ROOT in output.parents):
        parser.error("choose a folder outside the repository: the backup holds Wi-Fi passwords")
    output.mkdir(parents=True, exist_ok=True)
    path = output / f"chain-captain-{datetime.now():%Y%m%d-%H%M%S}.bin"

    esptool = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", args.port]
    subprocess.run([*esptool, "flash_id"], check=True)
    # esptool compares the MD5 computed by the chip with the received data.
    subprocess.run([*esptool, "read_flash", "0x0", hex(FLASH_SIZE), str(path)], check=True)
    return 0 if check(path) else 1


if __name__ == "__main__":
    sys.exit(main())
