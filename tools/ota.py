#!/usr/bin/env python3
"""Sign Capitano updates.

    ota.py keygen                 create the key pair, once
    ota.py pack FIRMWARE.bin      write capitano.ota, ready for a GitHub release

The private key stays in ~/.capitano, outside the repository. Whoever holds it can
install firmware on the device, and without it no further update can be signed:
keep a private copy. Needs the "cryptography" package, which esptool installs too.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import struct
import sys
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

ROOT = Path(__file__).resolve().parent.parent
PUBLIC_KEY = ROOT / "main/hal/ota_public_key.h"
DEFAULT_KEY = Path.home() / ".capitano" / "ota_private.pem"
MAGIC = b"CAPOTA01"
HEADER_SIZE = 160
SLOT_SIZE = 0x500000
PROJECT = "ChainCaptain-UserDemo"
DECLARATION = re.compile(r"inline constexpr char OtaPublicKey\[\] =.*?;", re.S)


def public_pem(key: ec.EllipticCurvePrivateKey) -> str:
    return key.public_key().public_bytes(
        serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo
    ).decode("ascii")


def load_key(path: Path) -> ec.EllipticCurvePrivateKey:
    key = serialization.load_pem_private_key(path.read_bytes(), password=None)
    if not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise SystemExit(f"{path} is not an ECDSA P-256 key")
    return key


def write_public_key(key: ec.EllipticCurvePrivateKey, header: Path) -> None:
    lines = "\n".join(f'    "{line}\\n"' for line in public_pem(key).splitlines())
    source = header.read_text(encoding="utf-8")
    declaration = f"inline constexpr char OtaPublicKey[] =\n{lines};"
    updated, count = DECLARATION.subn(lambda _: declaration, source)
    if count != 1:
        raise SystemExit(f"cannot find OtaPublicKey in {header}")
    header.write_text(updated, encoding="utf-8")


def keygen(key_path: Path, header: Path) -> None:
    if key_path.resolve().is_relative_to(ROOT):
        raise SystemExit("keep the private key outside the repository")
    if key_path.exists():
        print(f"Using the existing key {key_path}")
        key = load_key(key_path)
    else:
        key = ec.generate_private_key(ec.SECP256R1())
        key_path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        descriptor = os.open(key_path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(descriptor, "wb") as output:
            output.write(key.private_bytes(
                serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
        print(f"Private key: {key_path}  (never share it, keep a copy)")
    write_public_key(key, header)
    print(f"Public key:  {header}  (build and flash the firmware again)")


def pack(image_path: Path, key_path: Path, output: Path, header: Path) -> None:
    image = image_path.read_bytes()
    # esp_app_desc_t follows the image header and the first segment header.
    magic, = struct.unpack_from("<I", image, 32)
    if image[0] != 0xE9 or magic != 0xABCD5432:
        raise SystemExit(f"{image_path} is not an ESP-IDF application (use firmware.bin, not firmware.factory.bin)")
    version = image[48:80].split(b"\0")[0].decode("ascii")
    project = image[80:112].split(b"\0")[0].decode("ascii")
    match = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", version)
    if project != PROJECT or not match:
        raise SystemExit(f"unexpected project or version: {project} {version}")
    major, minor, patch = map(int, match.groups())
    if major > 0xFFFF or minor > 0xFF or patch > 0xFF or len(image) > SLOT_SIZE:
        raise SystemExit("version or size out of range")

    key = load_key(key_path)
    embedded = "".join(re.findall(r'"([^"\\]*)\\n"', header.read_text(encoding="utf-8")))
    if embedded != public_pem(key).replace("\n", ""):
        raise SystemExit(f"{key_path} does not match the public key in {header}: the device would refuse the update")

    signed = struct.pack("<8sII32s16x", MAGIC, major << 16 | minor << 8 | patch, len(image),
                         hashlib.sha256(image).digest())
    signature = key.sign(signed, ec.ECDSA(hashes.SHA256()))
    package_header = (signed + struct.pack("<H", len(signature)) + signature).ljust(HEADER_SIZE, b"\0")
    output.write_bytes(package_header + image)
    print(f"{output}: version {version}, {len(image)} bytes")
    print("Publish it as an asset named capitano.ota of the latest GitHub release.")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--key", type=Path, default=DEFAULT_KEY, help="private key (default: %(default)s)")
    parser.add_argument("--public", type=Path, default=PUBLIC_KEY, help=argparse.SUPPRESS)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("keygen")
    packer = commands.add_parser("pack")
    packer.add_argument("image", type=Path)
    packer.add_argument("--output", type=Path, default=Path("capitano.ota"))
    args = parser.parse_args()
    if args.command == "keygen":
        keygen(args.key, args.public)
    else:
        pack(args.image, args.key, args.output, args.public)
    return 0


if __name__ == "__main__":
    sys.exit(main())
