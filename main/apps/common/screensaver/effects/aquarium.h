/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// The life of the aquarium, without display and sensor. The world keeps its own up: x to the right, y up, in pixels
// from the center of the screen.
namespace aquarium {

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

// Every place is on the screen, however the device is turned.
constexpr float Reach   = 112.0F;
constexpr float Surface = 66.0F;
constexpr float Floor   = -78.0F;

struct Fish {
    Vector place;
    Vector speed;
    // From -1, looking to the left, to 1.
    float facing = 1.0F;
    // Half of the length.
    float size = 14.0F;
    int kind   = 0;
    // Where it goes, and for how long.
    Vector goal;
    float patience = 0.0F;
    // Radians of the tail.
    float swing = 0.0F;
    // From 1 to 0 after a fright.
    float fear = 0.0F;
};

struct Bubble {
    Vector place;
    float radius = 0.0F;
    float phase  = 0.0F;
};

struct Crab {
    float x     = 0.0F;
    float goal  = 0.0F;
    float pause = 0.0F;
    float steps = 0.0F;
    bool moving = false;
};

struct Motion {
    // Up on the screen, x to the right and y down, in g. Short when the device lies flat.
    Vector up{0.0F, -1.0F};
    // Degrees per second around the axis of the screen, positive clockwise.
    float turn = 0.0F;
    // Of the whole force, in g. 1 at rest.
    float force = 1.0F;
};

struct Guest {
    int kind   = 0;
    float size = 14.0F;
};

inline constexpr std::size_t MaximumFish = 8;

class Aquarium {
public:
    // The guests take the place of the fish that are always there. The largest ones come first.
    explicit Aquarium(std::uint32_t seed = 1, const std::vector<Guest>& guests = {});

    void step(float seconds, const Motion& motion);

    // Degrees of the world on the screen, positive clockwise.
    float angle() const
    {
        return _angle;
    }
    // Height of the water, with its waves.
    float surface(float x) const;
    float floor(float x) const;
    // How much the water moves to the right.
    float flow() const
    {
        return _slope_speed;
    }
    float time() const
    {
        return _time;
    }
    const std::vector<Fish>& fish() const
    {
        return _fish;
    }
    const std::array<Bubble, 12>& bubbles() const
    {
        return _bubbles;
    }
    const Crab& crab() const
    {
        return _crab;
    }

private:
    void turn(float seconds, const Motion& motion);
    void swim(Fish& fish, float seconds);
    static void makeRoom(Fish& first, Fish& second, float seconds);
    void rise(Bubble& bubble, float seconds);
    void walk(float seconds);
    void chooseGoal(Fish& fish);
    void place(Bubble& bubble, bool anywhere);

    motion_game::Random _random;
    float _time  = 0.0F;
    float _angle = 0.0F;
    // Of the surface, and its speed.
    float _slope       = 0.0F;
    float _slope_speed = 0.0F;
    // Height of the small waves.
    float _ripples = 0.0F;
    std::vector<Fish> _fish;
    std::array<Bubble, 12> _bubbles{};
    Crab _crab;
};

}  // namespace aquarium
