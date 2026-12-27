/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstdint>

// The snow in a glass ball, without display and sensor. In pixels from the center of the glass, x to the right and y
// down: the houses are fixed to the glass, the snow falls to where down really is.
namespace snow_globe {

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

inline constexpr float Radius = 92.0F;

struct Flake {
    Vector place;
    Vector speed;
    // From 0.6 to 1.4: the large ones fall faster.
    float size = 1.0F;
    // On the ground, and for how long.
    bool resting = false;
    float rest   = 0.0F;
};

struct Motion {
    // Towards the ground on the screen, in g. Short when the device lies flat.
    Vector down{0.0F, 1.0F};
    // Degrees per second around the axis of the screen.
    float turn = 0.0F;
    // Of the whole force, in g. 1 at rest.
    float force = 1.0F;
};

class SnowGlobe {
public:
    explicit SnowGlobe(std::uint32_t seed = 1);

    void step(float seconds, const Motion& motion);

    // Height of the snow on the ground. It gets lower when the snow is in the air.
    float ground(float x) const;
    // From 0 to 1, how much the snow whirls.
    float whirl() const
    {
        return _whirl;
    }
    const std::array<Flake, 110>& flakes() const
    {
        return _flakes;
    }

private:
    void fall(Flake& flake, float seconds, const Vector& down);

    motion_game::Random _random;
    float _time  = 0.0F;
    float _whirl = 0.0F;
    // From 0 to 1, the part of the flakes on the ground.
    float _settled = 0.5F;
    std::array<Flake, 110> _flakes{};
};

}  // namespace snow_globe
