#!/usr/bin/env python3
"""Make the strips of pictures of README.md from the screenshots in docs/ui.

Usage (from the repository root, with pillow installed):
    .venv/bin/python tools/readme_images.py
"""
from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

UI = Path(__file__).resolve().parent.parent / "docs/ui"
SIZE = 240
GAP = 20
RADIUS = 28

# A picture, or the place of one in a row of four: "two-players/sumo.png:0".
STRIPS = {
    "home": ["dashboard/weather", "menu/r3", "aquarium/rays", "phase11/snow_globe", "phase11/night_menu"],
    "daily": ["phase6/weather", "phase9/alarms_list", "phase12/assistant_answer", "phase12/lists_items",
              "phase10/night_clock"],
    "control": ["universal/tv", "quick-keys/keys", "phase3/remote", "phase7/ble_remote", "phase8/ir_analyzer_nec"],
    "lab": ["phase4/wifi_list", "phase7/wifi_guard", "phase7/lan_devices", "lan-ports/ports", "phase7/ble_trackers"],
    "tools": ["phase10/tuner", "phase10/spectrum", "sound-maker/tone", "phase10/stopwatch", "phase10/angle"],
    "games-motion": ["motion/tiny_planet_play", "motion/gone_fishing_pull", "motion/moon_lander_play",
                     "motion/lighthouse_wide", "motion/tea_time_play"],
    "games-flying": ["motion/paper_pilot_up", "motion/sky_glider_ring", "motion/mail_plane_play",
                     "motion/final_approach_play", "phase10/flight_school"],
    "games-classics": ["phase5/snake", "phase7/bricks", "phase7/2048", "turns/coin", "phase8/pet_adult"],
    "games-two": ["two-players/sea-battle", "two-players/tug-of-worlds:1", "two-players/liars-dice:1",
                  "two-players/sumo", "two-players/blind-pilot:1"],
}


def screen(name: str) -> Image.Image:
    name, _, place = name.partition(":")
    picture = Image.open(UI / f"{name}.png").convert("RGB")
    if place:
        # The rows have a margin of 3 pixels around each screen.
        left = int(place) * 246 + 3
        picture = picture.crop((left, 3, left + SIZE, 3 + SIZE))
    if picture.size != (SIZE, SIZE):
        raise SystemExit(f"{name}: {picture.size}")
    return picture


def rounded() -> Image.Image:
    mask = Image.new("L", (SIZE * 4, SIZE * 4))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, SIZE * 4 - 1, SIZE * 4 - 1), RADIUS * 4, fill=255)
    return mask.resize((SIZE, SIZE), Image.Resampling.LANCZOS)


def main() -> None:
    mask = rounded()
    # A thin edge: a pale screen must be seen on a white page, and a black one on a dark page.
    inside = mask.resize((SIZE - 2, SIZE - 2)).crop((-1, -1, SIZE - 1, SIZE - 1))
    edge = ImageChops.subtract(mask, inside)
    out = UI / "readme"
    out.mkdir(exist_ok=True)
    for name, screens in STRIPS.items():
        strip = Image.new("RGBA", (len(screens) * (SIZE + GAP) - GAP, SIZE), (0, 0, 0, 0))
        for index, item in enumerate(screens):
            picture = screen(item)
            picture.paste((0x9A, 0xA5, 0xB8), (0, 0), edge)
            strip.paste(picture, (index * (SIZE + GAP), 0), mask)
        strip.save(out / f"{name}.png", optimize=True)


if __name__ == "__main__":
    main()
