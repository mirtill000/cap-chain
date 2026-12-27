/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>

// The water of the aquarium, without display and sensor. Places are those of the world: x to the right, y up, in pixels
// from the center of the screen.
namespace aquarium {

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

// Waves of a box of water, as the sum of its standing waves. Each one swings with its own frequency, the short ones
// slower than the shallow water would, bounces on the glass and dies out; none of them changes how much water there is.
class Water {
public:
    static constexpr std::size_t Modes = 20;
    // Of the glass.
    static constexpr float Width = 240.0F;

    Water();

    // The slope is that of the surface at rest: 0 when only gravity pulls, the opposite of the push otherwise.
    void step(float seconds, float slope);
    // Pushes the water up around a place, with this speed in pixels per second.
    void disturb(float x, float speed, float width);
    // Small waves everywhere, for a time in seconds.
    void shake(float strength, float seconds, motion_game::Random& random);

    // Above the level at rest.
    float height(float x) const;
    // How fast the surface goes up.
    float rise(float x) const;
    // Of the water itself, at this height above the bottom. It fades with the depth.
    Vector current(float x, float above) const;

private:
    struct Mode {
        // Height and speed of the wave.
        float height = 0.0F;
        float speed  = 0.0F;
    };

    std::array<Mode, Modes> _modes{};
    // From 0, still, to 1, about to break: such waves lose more.
    float _steepness = 0.0F;
};

// Height of the surface at rest in a square glass turned by these degrees, always with the same water.
float levelAt(float degrees, float upright);

}  // namespace aquarium
