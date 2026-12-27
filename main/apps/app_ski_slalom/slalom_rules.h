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

// A slope with gates and trees, in pixels: x to the right from the middle, y downhill. No dependency on the hardware.
namespace ski_slalom {

inline constexpr float HalfSlope    = 112.0F;
inline constexpr int CourseGates    = 80;
inline constexpr int AllowedErrors  = 3;
inline constexpr float FirstGate    = 260.0F;
inline constexpr float TreeRadius   = 8.0F;
inline constexpr float FallSeconds  = 1.1F;
inline constexpr float LongestRun   = 150.0F;
inline constexpr float LargestAngle = 62.0F;

enum Event : std::uint8_t {
    Passed   = 1U << 0U,
    Missed   = 1U << 1U,
    Fallen   = 1U << 2U,
    Finished = 1U << 3U,
};

struct Skier {
    float x = 0.0F;
    float y = 0.0F;
    // Degrees from straight down, positive to the right.
    float angle = 0.0F;
    float speed = 0.0F;
};

struct Gate {
    float x    = 0.0F;
    float y    = 0.0F;
    float half = 30.0F;
    bool red   = true;
    // It has been passed or missed.
    bool done   = false;
    bool passed = false;
};

struct Tree {
    float x    = 0.0F;
    float y    = 0.0F;
    float size = 1.0F;
    bool hit   = false;
};

class Rules {
public:
    static constexpr std::size_t GateCount = 9;
    static constexpr std::size_t TreeCount = 12;

    void start(std::uint32_t seed);
    // Steering from -1 to 1, and from -1 to brake to 1 to go faster. Returns the events.
    std::uint8_t step(float steer, float rush, float seconds);

    const Skier& skier() const
    {
        return _skier;
    }
    const std::array<Gate, GateCount>& gates() const
    {
        return _gates;
    }
    const std::array<Tree, TreeCount>& trees() const
    {
        return _trees;
    }
    // Where the course ends.
    float finish() const
    {
        return _finish;
    }
    int score() const
    {
        return _score;
    }
    int errorsLeft() const
    {
        return AllowedErrors - _errors;
    }
    int passed() const
    {
        return _passed;
    }
    int lastPoints() const
    {
        return _last_points;
    }
    float fallen() const
    {
        return _fallen;
    }
    bool finished() const
    {
        return _finished;
    }
    bool over() const
    {
        return _finished || _errors >= AllowedErrors || _time >= LongestRun;
    }

private:
    Gate nextGate();
    void plant(Tree& tree, float y);
    float pathAt(float y) const;
    std::uint8_t checkGates();
    std::uint8_t checkTrees();

    motion_game::Random _random;
    Skier _skier;
    std::array<Gate, GateCount> _gates{};
    std::array<Tree, TreeCount> _trees{};
    Gate _last;
    float _finish    = 0.0F;
    float _last_tree = 0.0F;
    float _time      = 0.0F;
    float _fallen    = 0.0F;
    int _made        = 0;
    int _score       = 0;
    int _row         = 0;
    int _passed      = 0;
    int _errors      = 0;
    int _last_points = 0;
    bool _finished   = false;
};

}  // namespace ski_slalom
