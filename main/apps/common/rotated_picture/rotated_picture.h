/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

// Smooth rotation between two pictures of 16 bits per pixel. M5GFX draws it only with the colors of the device, not
// with those of the simulator. No dependency on the display.
namespace rotated_picture {

struct Picture {
    std::uint16_t* pixels = nullptr;
    int width             = 0;
    int height            = 0;
    // The two bytes of each color are exchanged.
    bool swapped = false;
};

// Draws the whole source with its center at x, y, turned clockwise by some degrees. The two must have the same colors.
void draw(const Picture& source, const Picture& target, float x, float y, float degrees);

}  // namespace rotated_picture
