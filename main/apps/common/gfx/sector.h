/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

namespace gfx {

// A slice of a circle, less than half of it, with the pixels of M5GFX's fillArc without the inner radius. That one
// tries every pixel of the half circle: a large slice took a million instructions. No dependency on the display.
class Sector {
public:
    struct Span {
        int first = 0;
        // Empty when it is less than the first.
        int last = -1;
    };

    // Degrees start from the right side, clockwise.
    Sector(int radius, float start, float end);
    // The pixels of this row, from the center.
    Span row(int y) const;

private:
    // The pixels up to a line, or those after it.
    struct Side {
        float slope = 0.0F;
        float shift = 0.0F;
        bool before = false;

        void cut(int y, Span& span) const;
    };

    int _limit = 0;
    int _left  = 0;
    int _right = 0;
    int _top   = 0;
    int _down  = 0;
    Side _start;
    Side _end;
};

}  // namespace gfx
