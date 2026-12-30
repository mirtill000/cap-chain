/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <cstdint>
#include <optional>

// A round field with a paddle for each player: everyone defends the half that is nearer. Each device decides only what
// happens in its own half and tells the other one, so that a slow radio never takes a ball away.
// Places are pixels from the center, x to the right and y down as seen by this player: the other one sees them turned
// by 180 degrees. Angles are those of the devices, 0 in the middle of the own half, positive clockwise. No dependency
// on the hardware.
namespace ring_pong {

inline constexpr float BallRadius  = 7.0F;
inline constexpr float HitRadius   = 91.0F;
inline constexpr float FieldRadius = HitRadius + BallRadius;
// The paddle stops here, before the half of the other one.
inline constexpr float FarthestPaddle = 74.0F;
inline constexpr float FarthestAim    = 64.0F;
inline constexpr int PointsToWin      = 5;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

enum class Phase : std::uint8_t {
    // The ball grows in the center, then goes to the other one.
    Serving,
    // It comes, and this device decides.
    Coming,
    // It goes, and the other device decides. At the edge it waits for the news.
    Going,
    // A point was made.
    Lost,
    Over,
};

enum Event : std::uint8_t {
    Hit      = 1U << 0U,
    TheirHit = 1U << 1U,
    Missed   = 1U << 2U,
    Won      = 1U << 3U,
    Served   = 1U << 4U,
    Ended    = 1U << 5U,
};

// What the other device has to know, as it sees it.
struct News {
    enum class Kind : std::uint8_t { Ball, Point };

    Kind kind = Kind::Ball;
    // Where the ball leaves from, and the angle of its half where it arrives.
    float x       = 0.0F;
    float y       = 0.0F;
    float landing = 0.0F;
    float speed   = 0.0F;
    // Balls that the sender has missed.
    int missed = 0;
};

class Rules {
public:
    void start(std::uint32_t seed, bool serves);
    // The angle of the device in degrees.
    std::uint8_t step(float angle, float seconds);
    std::uint8_t receive(const News& news);
    std::optional<News> takeNews();

    Phase phase() const
    {
        return _phase;
    }
    Vector ball() const
    {
        return _ball;
    }
    // Where the paddle is: the angle of the device within its limits.
    float paddle() const
    {
        return _paddle;
    }
    float paddleDegrees() const;
    float speed() const
    {
        return _speed;
    }
    // Where the ball arrives, in the half of who receives it.
    float landing() const
    {
        return _landing;
    }
    // From 0 to 1 before a serve.
    float serveProgress() const;
    bool serves() const
    {
        return _serves;
    }
    int points() const
    {
        return _points;
    }
    int theirPoints() const
    {
        return _missed;
    }
    int rally() const
    {
        return _rally;
    }
    bool won() const
    {
        return _points >= PointsToWin;
    }

private:
    void launch(const Vector& from, float landing, float speed);
    void aim(float degrees);
    void wait(bool serves);

    motion_game::Random _random;
    Phase _phase = Phase::Over;
    Vector _ball;
    Vector _direction;
    float _paddle  = 0.0F;
    float _landing = 0.0F;
    float _speed   = 0.0F;
    float _seconds = 0.0F;
    bool _serves   = false;
    int _points    = 0;
    int _missed    = 0;
    int _rally     = 0;
    std::optional<News> _news;
};

}  // namespace ring_pong
