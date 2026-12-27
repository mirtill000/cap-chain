#!/usr/bin/env python3
"""Publish a signed Capitano update, from your own computer.

    ~/.platformio/penv/bin/python tools/release.py
    Windows: %USERPROFILE%\\.platformio\\penv\\Scripts\\python tools\\release.py

It checks the repository, creates the key pair the first time, builds the firmware, signs it and
publishes it as the latest GitHub release, where the Update app looks for it. It asks before each
step that leaves this computer. The private key stays in ~/.capitano: keep a copy of it.
"""
from __future__ import annotations

import hashlib
import re
import shutil
import subprocess
import sys
import urllib.request
import webbrowser
from pathlib import Path

try:
    import ota
except ImportError:
    raise SystemExit("The cryptography package is missing: use the Python of PlatformIO, as shown in docs/update.md")

ROOT = ota.ROOT
REPOSITORY = "mirtill000/cap-chain"
BRANCH = "capitano"
BUILD = ROOT / ".pio/build/capitano"
LATEST = f"https://github.com/{REPOSITORY}/releases/latest/download/capitano.ota"


def git(*args: str) -> str:
    return subprocess.run(["git", *args], cwd=ROOT, check=True, text=True, stdout=subprocess.PIPE).stdout.strip()


def agrees(question: str) -> bool:
    try:
        return input(f"{question} [y/N] ").strip().lower() in ("y", "yes")
    except EOFError:
        return False


def find_pio() -> str:
    beside = Path(sys.executable).with_name("pio.exe" if sys.platform == "win32" else "pio")
    found = str(beside) if beside.exists() else shutil.which("pio")
    if not found:
        raise SystemExit("PlatformIO not found")
    return found


def check_repository() -> str:
    """Return the version. The release must match what everyone can read on GitHub."""
    if git("rev-parse", "--abbrev-ref", "HEAD") != BRANCH:
        raise SystemExit(f"switch to the branch first: git checkout {BRANCH}")
    # A public key made earlier is committed later by check_key().
    key = ota.PUBLIC_KEY.relative_to(ROOT).as_posix()
    changed = [line for line in git("diff", "HEAD", "--name-only").splitlines() if line != key]
    if changed:
        raise SystemExit("these files have changes to commit or undo first:\n  " + "\n  ".join(changed))
    git("fetch", "--quiet", "origin", BRANCH)
    if git("rev-parse", "HEAD") != git("rev-parse", f"origin/{BRANCH}"):
        raise SystemExit(f"this copy is not the one on GitHub: git pull origin {BRANCH}, then git push origin {BRANCH}")
    match = re.search(r'PROJECT_VER "(\d+\.\d+\.\d+)"', (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))
    if not match:
        raise SystemExit("PROJECT_VER not found in CMakeLists.txt")
    if git("ls-remote", "--tags", "origin", f"refs/tags/v{match[1]}"):
        raise SystemExit(f"version {match[1]} is already published: increase PROJECT_VER in CMakeLists.txt")
    return match[1]


def check_key() -> bool:
    """Return whether the public key was added now: then the device does not have it yet."""
    published = "".join(re.findall(r'"([^"\\]*)\\n"', ota.PUBLIC_KEY.read_text(encoding="utf-8")))
    if not ota.DEFAULT_KEY.exists():
        if published:
            raise SystemExit(f"{ota.DEFAULT_KEY} is missing: copy it here from the computer that has it")
        if not agrees(f"There is no key yet. Create it in {ota.DEFAULT_KEY}?"):
            raise SystemExit("nothing was done")
    elif published and published != ota.public_pem(ota.load_key(ota.DEFAULT_KEY)).replace("\n", ""):
        raise SystemExit(f"{ota.DEFAULT_KEY} is not the key of the firmware: the device would refuse every update")
    ota.keygen(ota.DEFAULT_KEY, ota.PUBLIC_KEY)
    if not git("status", "--porcelain", "--", str(ota.PUBLIC_KEY)):
        return False
    if not agrees(f"Commit the public key and push it to {REPOSITORY}?"):
        git("checkout", "--", str(ota.PUBLIC_KEY))
        raise SystemExit("nothing was published")
    git("commit", "--quiet", "-m", "Add the update public key", "--", str(ota.PUBLIC_KEY))
    try:
        git("push", "--quiet", "origin", BRANCH)
    except subprocess.CalledProcessError:
        raise SystemExit("the key is committed here, but GitHub refused it: sign in with gh auth login and "
                         f"gh auth setup-git, then git push origin {BRANCH}, and start again") from None
    return True


def publish(version: str, package: Path) -> None:
    tag = f"v{version}"
    commit = git("rev-parse", "HEAD")
    title = f"Capitano {version}"
    gh = shutil.which("gh")
    if gh and subprocess.run([gh, "auth", "status"], capture_output=True).returncode == 0:
        subprocess.run([gh, "release", "create", tag, str(package), "--repo", REPOSITORY, "--target", commit,
                        "--title", title, "--notes", "Install it from Settings, Update.", "--latest"], check=True)
        return
    page = f"https://github.com/{REPOSITORY}/releases/new?tag={tag}&target={BRANCH}&title=Capitano+{version}"
    print(f"\nGitHub opens in the browser. Drop this file in the page, then press Publish release:\n  {package}\n  {page}")
    webbrowser.open(page)
    input("Press Enter once it is published ")


def check_download(package: Path) -> None:
    with urllib.request.urlopen(LATEST, timeout=60) as answer:
        downloaded = hashlib.sha256(answer.read()).digest()
    if downloaded != hashlib.sha256(package.read_bytes()).digest():
        raise SystemExit(f"{LATEST} is another file: check the release page")
    print("The Update app can find it now.")


def main() -> int:
    if len(sys.argv) > 1:
        print(__doc__)
        return 0
    pio = find_pio()
    version = check_repository()
    new_key = check_key()

    # A build made before the key would refuse every update.
    subprocess.run([pio, "run"], cwd=ROOT, check=True)
    package = BUILD / "capitano.ota"
    ota.pack(BUILD / "firmware.bin", ota.DEFAULT_KEY, package, ota.PUBLIC_KEY)
    built = package.read_bytes()[ota.HEADER_SIZE + 48:ota.HEADER_SIZE + 80].split(b"\0")[0].decode("ascii")
    if built != version:
        raise SystemExit(f"the firmware is version {built}, not {version}: delete .pio and try again")

    if new_key:
        print("\nThe firmware on the device does not have this key. Install this version once via USB:\n  pio run -t upload")
    if not agrees(f"\nPublish version {version} on {REPOSITORY}, where everyone can download it?"):
        print(f"Not published. The package is {package}")
        return 0
    publish(version, package)
    check_download(package)
    return 0


if __name__ == "__main__":
    sys.exit(main())
