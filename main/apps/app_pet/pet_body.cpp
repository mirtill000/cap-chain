/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pet_body.h"

#include <algorithm>
#include <cmath>

namespace {

// Its feet hold until here, then it slides.
constexpr float Grip       = 0.35F;
constexpr float SlideForce = 420.0F;
constexpr float SlideDrag  = 1.6F;
constexpr float Brake      = 9.0F;
constexpr float SideBounce = 0.25F;

constexpr float HomeAfter = 1.2F;
constexpr float HomeSpeed = 34.0F;
constexpr float RunSpeed  = 46.0F;
constexpr float RunRate   = 6.0F;

constexpr float BallForce  = 330.0F;
constexpr float BallDrag   = 0.9F;
constexpr float BallBounce = 0.3F;
constexpr float BallWeight = 520.0F;
constexpr float KickSpeed  = 165.0F;
constexpr float KickRise   = 150.0F;
constexpr float KickReach  = 40.0F;
constexpr float KickPause  = 0.5F;

// More than what a game or a walk needs.
constexpr float WhirlForce  = 0.8F;
constexpr float WhirlTurn   = 260.0F;
constexpr float WhirlTime   = 0.45F;
constexpr float DizzyLength = 3.0F;

constexpr float SwingTilt     = 0.3F;
constexpr float FastestSwing  = 0.35F;
constexpr float LongestSwing  = 2.5F;
constexpr float LargestStride = 6.2831853F;

float follow(float value, float target, float rate, float seconds)
{
    return target + (value - target) * std::exp(-rate * seconds);
}

bool take(bool& news)
{
    const bool result = news;
    news              = false;
    return result;
}

}  // namespace

namespace pet {

void Body::step(float seconds, const Hand& hand, bool walks)
{
    const float tilt = std::clamp(hand.tilt, -1.0F, 1.0F);
    feel(seconds, hand);
    _lean        = follow(_lean, tilt, 8.0F, seconds);
    _bump        = std::max(0.0F, _bump - 4.0F * seconds);
    _catch_pause = std::max(0.0F, _catch_pause - seconds);
    if (!walks) {
        _speed = 0.0F;
        stopGame();
        return;
    }
    if (playing()) {
        chase(seconds, tilt);
        _game_left = std::max(0.0F, _game_left - seconds);
    } else {
        stand(seconds, tilt);
    }
    _x += _speed * seconds;
    hold();
    _stride = std::fmod(_stride + std::abs(_speed) * 0.16F * seconds, LargestStride);
}

void Body::feel(float seconds, const Hand& hand)
{
    const bool whirled = std::abs(hand.force - 1.0F) > WhirlForce || std::abs(hand.turn) > WhirlTurn;
    // Calms down slower than it builds up: a shake has quiet moments at both ends.
    _whirl = std::clamp(_whirl + (whirled ? seconds : -0.4F * seconds), 0.0F, WhirlTime);
    if (_dizzy > 0.0F) {
        _dizzy = std::max(0.0F, _dizzy - seconds);
        _whirl = 0.0F;
    } else if (_whirl >= WhirlTime) {
        _dizzy     = DizzyLength;
        _whirl     = 0.0F;
        _swings    = 0;
        _new_dizzy = true;
        stopGame();
    }

    _side_since += seconds;
    if (_side_since > LongestSwing) {
        _side   = 0;
        _swings = 0;
    }
    const int side = hand.tilt > SwingTilt ? 1 : (hand.tilt < -SwingTilt ? -1 : 0);
    if (side == 0 || side == _side) {
        return;
    }
    const bool gentle = _side != 0 && _side_since >= FastestSwing && !dizzy() && !playing();
    _swings           = gentle ? _swings + 1 : 0;
    _new_swing        = gentle;
    _side             = side;
    _side_since       = 0.0F;
}

void Body::stand(float seconds, float tilt)
{
    if (std::abs(tilt) > Grip) {
        _still           = 0.0F;
        const float pull = tilt - std::copysign(Grip, tilt);
        _speed           = follow(_speed + pull * SlideForce * seconds, 0.0F, SlideDrag, seconds);
        return;
    }
    _still += seconds;
    // On a level ground it walks back to its place.
    const bool home  = _still > HomeAfter && std::abs(_x) > 2.0F && !dizzy();
    const float want = home ? -std::copysign(std::min(HomeSpeed, std::abs(_x) * 4.0F), _x) : 0.0F;
    _speed           = follow(_speed, want, Brake, seconds);
}

void Body::chase(float seconds, float tilt)
{
    _ball.speed = follow(_ball.speed + tilt * BallForce * seconds, 0.0F, BallDrag, seconds);
    _ball.rise -= BallWeight * seconds;
    _ball.y += _ball.rise * seconds;
    if (_ball.y <= 0.0F) {
        _ball.y    = 0.0F;
        _ball.rise = _ball.rise < -60.0F ? -_ball.rise * 0.5F : 0.0F;
    }
    const float before = _ball.x;
    _ball.x += _ball.speed * seconds;
    if (std::abs(_ball.x) > BallReach) {
        _ball.x     = std::copysign(BallReach, _ball.x);
        _ball.speed = -_ball.speed * BallBounce;
    }
    _ball.rolled = std::fmod(_ball.rolled + (_ball.x - before) / BallRadius, LargestStride);

    const float way = _ball.x - _x;
    _speed          = follow(_speed, std::copysign(std::min(RunSpeed, std::abs(way) * 3.0F), way), RunRate, seconds);
    if (std::abs(way) < KickReach && _catch_pause <= 0.0F) {
        // To the side with more room, over its head when it has to. Then only a tilt brings the ball back soon.
        const float side = _x > 0.0F ? -1.0F : 1.0F;
        const bool over  = side * way < 0.0F;
        _ball.speed      = side * KickSpeed;
        _ball.rise       = over ? KickRise * 1.7F : KickRise;
        _catch_pause     = over ? KickPause * 2.0F : KickPause;
        _bump            = 1.0F;
        _new_catch       = true;
        ++_catches;
    }
}

void Body::hold()
{
    if (std::abs(_x) <= Reach) {
        return;
    }
    _x = std::copysign(Reach, _x);
    if (_speed * _x > 0.0F) {
        if (std::abs(_speed) > 40.0F) {
            _bump = 1.0F;
        }
        _speed = -_speed * SideBounce;
    }
}

void Body::startGame()
{
    _game_left       = GameLength;
    _catches         = 0;
    _swings          = 0;
    _new_catch       = false;
    _catch_pause     = 0.3F;
    const float from = _x > 0.0F ? -1.0F : 1.0F;
    _ball            = {from * BallReach, 50.0F, -from * 60.0F, 0.0F, 0.0F};
}

void Body::stopGame()
{
    _game_left = 0.0F;
}

bool Body::takeCatch()
{
    return take(_new_catch);
}

bool Body::takeDizzy()
{
    return take(_new_dizzy);
}

bool Body::takeSwing()
{
    return take(_new_swing);
}

}  // namespace pet
