/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>

// The small games of the pet, without display or sensor. Pixels from the middle of the ground, positive to the right
// and upwards.
namespace pet {

// Berries fall: the pet runs under them. A chili burns, and it stops for a moment.
class Berries {
public:
    static constexpr float Length  = 20.0F;
    static constexpr float Reach   = 84.0F;
    static constexpr float Top     = 150.0F;
    static constexpr float Mouth   = 44.0F;
    static constexpr float Grasp   = 27.0F;
    static constexpr float Burning = 1.1F;

    enum Event : std::uint8_t {
        Nothing = 0,
        Eaten   = 1,
        Burnt   = 2,
    };

    struct Item {
        float x     = 0.0F;
        float y     = 0.0F;
        bool chili  = false;
        bool flying = false;
    };

    void start(std::uint32_t seed);
    void stop()
    {
        _left = 0.0F;
    }
    // Tilt from -1 to 1, positive when the right side is lower.
    std::uint8_t step(float seconds, float tilt);

    bool playing() const
    {
        return _left > 0.0F;
    }
    float secondsLeft() const
    {
        return _left;
    }
    float x() const
    {
        return _x;
    }
    float speed() const
    {
        return _speed;
    }
    float stride() const
    {
        return _stride;
    }
    bool burning() const
    {
        return _burning > 0.0F;
    }
    int eaten() const
    {
        return _eaten;
    }
    const std::array<Item, 6>& items() const
    {
        return _items;
    }

private:
    motion_game::Random _random;
    std::array<Item, 6> _items{};
    float _left    = 0.0F;
    float _x       = 0.0F;
    float _speed   = 0.0F;
    float _stride  = 0.0F;
    float _burning = 0.0F;
    float _pause   = 0.0F;
    int _eaten     = 0;
    int _thrown    = 0;
};

// A berry goes under one of three cups, and the cups change places.
class Cups {
public:
    static constexpr int Rounds = 5;
    static constexpr int Count  = 3;

    enum class Phase : std::uint8_t {
        // The cup is up, and the berry is seen.
        Show,
        Mix,
        Choose,
        // The chosen one is up, and that with the berry.
        Tell,
        Over,
    };

    void start(std::uint32_t seed);
    void stop()
    {
        _phase = Phase::Over;
    }
    // True when a round starts, a swap ends or an answer is over: for the sounds.
    bool step(float seconds);
    // A place from 0 to 2. Only while it can be chosen.
    bool choose(int place);

    Phase phase() const
    {
        return _phase;
    }
    int round() const
    {
        return _round;
    }
    int found() const
    {
        return _found;
    }
    bool right() const
    {
        return _right;
    }
    // Place of a cup, from 0 to 2, also between two of them.
    float placeOf(int cup) const;
    // Which one of the two passes in front, from -1 to 1.
    float depthOf(int cup) const;
    // From 0 to 1.
    float liftOf(int cup) const;
    int berry() const
    {
        return _berry;
    }

private:
    void swap();
    // From 0 to count - 1.
    int draw(int count);
    float swapSeconds() const;

    motion_game::Random _random;
    // The place of each cup, that of the end during a swap.
    std::array<int, Count> _place{};
    Phase _phase = Phase::Over;
    int _berry   = 0;
    int _round   = 0;
    int _found   = 0;
    int _swaps   = 0;
    int _one     = 0;
    int _two     = 0;
    int _chosen  = 0;
    bool _right  = false;
    float _time  = 0.0F;
};

}  // namespace pet
