/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "simulated_motion.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Pi           = 3.14159265F;
constexpr float Radians      = Pi / 180.0F;
constexpr float TiltDegrees  = 22.0F;
constexpr float TiltSpeed    = 6.0F;
constexpr float StandDegrees = 70.0F;
constexpr float StandSpeed   = 4.0F;
constexpr float TurnSpeed    = 140.0F;
constexpr float TurnFollow   = 10.0F;
constexpr float FlickSeconds = 0.24F;
constexpr float FlickDegrees = 35.0F;
constexpr float StepSeconds  = 0.002F;

float follow(float value, float target, float speed, float seconds)
{
    return value + (target - value) * std::min(1.0F, speed * seconds);
}

}  // namespace

SimulatedMotion::Matrix SimulatedMotion::attitude() const
{
    // From the axes of the device (x right, y up, z out of the screen) to those of the room (z up).
    const auto around = [](int axis, float degrees) {
        const float sine   = std::sin(degrees * Radians);
        const float cosine = std::cos(degrees * Radians);
        const int second   = (axis + 1) % 3;
        const int third    = (axis + 2) % 3;
        Matrix matrix{};
        matrix[axis][axis]     = 1.0F;
        matrix[second][second] = cosine;
        matrix[third][third]   = cosine;
        matrix[second][third]  = -sine;
        matrix[third][second]  = sine;
        return matrix;
    };
    const auto multiply = [](const Matrix& a, const Matrix& b) {
        Matrix result{};
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                for (int index = 0; index < 3; ++index) {
                    result[row][column] += a[row][index] * b[index][column];
                }
            }
        }
        return result;
    };
    // Out quickly and back again, the upper side first.
    const float phase = std::min(_flick_seconds / FlickSeconds, 1.0F);
    const float flick = _flick_sign * FlickDegrees * std::sin(phase * Pi) * std::sin(phase * Pi);
    // The upper side rises when the near one is lowered.
    const Matrix hold = around(0, _stand);
    const Matrix turn = around(2, -_turn);
    const Matrix tilt = multiply(around(1, _right), around(0, _near + flick));
    return multiply(multiply(hold, tilt), turn);
}

void SimulatedMotion::advance(float seconds)
{
    const auto direction = [](bool negative, bool positive) {
        return (positive ? 1.0F : 0.0F) - (negative ? 1.0F : 0.0F);
    };
    _stand = follow(_stand, _standing ? StandDegrees : 0.0F, StandSpeed, seconds);
    _right = follow(_right, direction(_keys.left, _keys.right) * TiltDegrees, TiltSpeed, seconds);
    _near  = follow(_near, direction(_keys.away, _keys.near) * TiltDegrees, TiltSpeed, seconds);
    _turn_rate =
        follow(_turn_rate, direction(_keys.counterclockwise, _keys.clockwise) * TurnSpeed, TurnFollow, seconds);
    _turn += _turn_rate * seconds;
    _flick_seconds += seconds;
}

SimulatedMotion::Output SimulatedMotion::update(const Keys& keys, float seconds)
{
    _keys = keys;
    if (keys.stand) {
        _standing = !_standing;
    }
    if (keys.level) {
        _turn = 0.0F;
    }
    if ((keys.flickForward || keys.flickBack) && _flick_seconds >= FlickSeconds) {
        _flick_seconds = 0.0F;
        _flick_sign    = keys.flickBack ? 1.0F : -1.0F;
    }

    // The gyroscope measures the end of the time that passed.
    const float step = std::min(seconds, StepSeconds);
    advance(seconds - step);
    const Matrix before = attitude();
    advance(step);
    const Matrix after = attitude();

    // The rotation between the two positions, seen from the device.
    const auto component = [&before, &after](int row, int column) {
        float sum = 0.0F;
        for (int index = 0; index < 3; ++index) {
            sum += before[index][row] * after[index][column];
        }
        return sum;
    };
    const float scale = step > 0.0F ? 0.5F / step / Radians : 0.0F;
    const float x     = (component(2, 1) - component(1, 2)) * scale;
    const float y     = (component(0, 2) - component(2, 0)) * scale;
    const float z     = (component(1, 0) - component(0, 1)) * scale;

    // The firmware counts y downwards.
    Output output;
    output.acceleration = {after[2][0], -after[2][1], after[2][2]};
    output.rotation     = {x, -y, z};
    return output;
}
