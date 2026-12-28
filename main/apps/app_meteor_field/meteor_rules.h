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

// A small ship among drifting rocks, in pixels: x to the right, y down. What leaves one side comes back from the other.
// No dependency on the hardware.
namespace meteor_field {

inline constexpr float FieldSize     = 240.0F;
inline constexpr float ShipRadius    = 8.0F;
inline constexpr int FirstShips      = 3;
inline constexpr float LongestRun    = 180.0F;
inline constexpr float ShieldSeconds = 2.5F;
inline constexpr float TripleSeconds = 9.0F;
inline constexpr float StarRadius    = 9.0F;
inline constexpr float StarSeconds   = 8.0F;

enum Event : std::uint8_t {
    Fired   = 1U << 0U,
    Broken  = 1U << 1U,
    Crashed = 1U << 2U,
    Cleared = 1U << 3U,
    Caught  = 1U << 4U,
};

struct Ship {
    float x      = FieldSize / 2.0F;
    float y      = FieldSize / 2.0F;
    float speedX = 0.0F;
    float speedY = 0.0F;
    // Degrees clockwise from the top.
    float heading = 0.0F;
    // From 0 to 1.
    float thrust = 0.0F;
};

struct Rock {
    float x      = 0.0F;
    float y      = 0.0F;
    float speedX = 0.0F;
    float speedY = 0.0F;
    float angle  = 0.0F;
    // Degrees per second.
    float spin = 0.0F;
    // From 0, the smallest, to 2. Negative when it is not there.
    int size = -1;
    // Its shape.
    std::uint8_t kind = 0;

    bool alive() const
    {
        return size >= 0;
    }
};

struct Shot {
    float x      = 0.0F;
    float y      = 0.0F;
    float speedX = 0.0F;
    float speedY = 0.0F;
    float left   = 0.0F;
};

float rockRadius(int size);
// The shortest way between two places, around the sides too.
float shortWay(float from, float to);

class Rules {
public:
    static constexpr std::size_t RockCount = 32;
    static constexpr std::size_t ShotCount = 24;

    void start(std::uint32_t seed);
    // Tilt from -1 to 1, positive to the right and towards the player. Returns the events.
    std::uint8_t step(float tilt_x, float tilt_y, bool fire, float seconds);

    const Ship& ship() const
    {
        return _ship;
    }
    // Between a crash and the next ship.
    bool shipGone() const
    {
        return _gone > 0.0F;
    }
    float shield() const
    {
        return _shield;
    }
    float triple() const
    {
        return _triple;
    }
    const std::array<Rock, RockCount>& rocks() const
    {
        return _rocks;
    }
    const std::array<Shot, ShotCount>& shots() const
    {
        return _shots;
    }
    // Gives three shots at a time.
    bool starThere() const
    {
        return _star_left > 0.0F;
    }
    float starLeft() const
    {
        return _star_left;
    }
    float starX() const
    {
        return _star_x;
    }
    float starY() const
    {
        return _star_y;
    }
    // Where the last rock broke, or the ship crashed, and how big it was.
    float eventX() const
    {
        return _event_x;
    }
    float eventY() const
    {
        return _event_y;
    }
    int eventSize() const
    {
        return _event_size;
    }
    int lastPoints() const
    {
        return _last_points;
    }

    int score() const
    {
        return _score;
    }
    int ships() const
    {
        return _ships;
    }
    int wave() const
    {
        return _wave;
    }
    float timeLeft() const
    {
        return LongestRun > _time ? LongestRun - _time : 0.0F;
    }
    bool over() const
    {
        return _ships <= 0 || _time >= LongestRun;
    }

private:
    void startWave();
    void addRock(float x, float y, int size, float direction);
    void moveShip(float tilt_x, float tilt_y, float seconds);
    std::uint8_t shoot(bool fire, float seconds);
    void addShot(float degrees);
    void breakRock(Rock& rock);
    std::uint8_t checkShots();
    std::uint8_t checkShip();

    motion_game::Random _random;
    Ship _ship;
    std::array<Rock, RockCount> _rocks{};
    std::array<Shot, ShotCount> _shots{};
    std::size_t _next_shot = 0;
    float _reload          = 0.0F;
    float _time            = 0.0F;
    float _pause           = 0.0F;
    float _gone            = 0.0F;
    float _shield          = 0.0F;
    float _triple          = 0.0F;
    float _star_x          = 0.0F;
    float _star_y          = 0.0F;
    float _star_left       = 0.0F;
    float _event_x         = 0.0F;
    float _event_y         = 0.0F;
    int _event_size        = 0;
    int _last_points       = 0;
    int _score             = 0;
    int _ships             = FirstShips;
    int _wave              = 0;
    // Rocks broken since the last star.
    int _since_star = 0;
};

}  // namespace meteor_field
