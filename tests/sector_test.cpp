/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/gfx/sector.h>
#include <cmath>
#include <initializer_list>

namespace {

// The rule of M5GFX for each pixel, for a slice without the inner radius.
struct Reference {
    static constexpr float Radians = 3.14159265358979F / 180.0F;
    int radius;
    float start;
    float end;

    static float normalized(float degrees)
    {
        const float rest = std::fmod(degrees, 360.0F);
        return rest < 0.0F ? std::fmod(rest + 360.0F, 360.0F) : rest;
    }
    bool shows(int x, int y) const
    {
        const float from     = normalized(start);
        const float to       = normalized(end);
        const float from_cos = std::cos(from * Radians);
        const float to_cos   = std::cos(to * Radians);
        const bool right     = (to >= 270 || to < 90) && (from >= 270 || from < 90);
        const bool left      = to < 270 && to >= 90 && from < 270 && from >= 90;
        if ((right && x < 0) || (left && x > 0) || (to >= 180 && from >= 180 && y > 0) ||
            (to < 180 && from < 180 && y < 0) || std::abs(y) > radius) {
            return false;
        }
        const float first = (y + 0.5F / from_cos) * (from_cos / std::sin(from * Radians));
        const float last  = (y - 0.5F / to_cos) * (to_cos / std::sin(to * Radians));
        return x * x < radius * (radius + 1) - y * y && (from >= 180) != (x <= first) && (to < 180) != (x <= last);
    }
};

}  // namespace

int main()
{
    for (const int radius : {1, 7, 45, 157}) {
        for (const float half : {1.0F, 6.48F, 9.0F, 21.6F, 30.0F, 75.0F}) {
            for (float middle = -200.0F; middle < 200.0F; middle += radius > 50 ? 13.7F : 4.3F) {
                const gfx::Sector sector(radius, middle - half, middle + half);
                const Reference reference{radius, middle - half, middle + half};
                int wrong = 0;
                for (int y = -radius - 2; y <= radius + 2; ++y) {
                    const auto span = sector.row(y);
                    for (int x = -radius - 2; x <= radius + 2; ++x) {
                        wrong += (x >= span.first && x <= span.last) != reference.shows(x, y);
                    }
                }
                CHECK(wrong == 0);
            }
        }
    }
    return finish();
}
