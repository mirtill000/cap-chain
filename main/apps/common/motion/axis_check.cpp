/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "axis_check.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Degrees         = 180.0F / 3.14159265F;
constexpr float FlatSeconds     = 0.8F;
constexpr float HeldSeconds     = 0.3F;
constexpr float StillRate       = 8.0F;
constexpr float HeldRate        = 25.0F;
constexpr float RaisedDegrees   = 18.0F;
constexpr float TurnedDegrees   = 50.0F;
constexpr float RaiseTolerance  = 10.0F;
constexpr float OtherTolerance  = 15.0F;
constexpr float QuarterMinimum  = 75.0F;
constexpr float QuarterMaximum  = 105.0F;
constexpr float WeightTolerance = 0.08F;

float raised(float acceleration)
{
    return std::asin(std::clamp(acceleration, -1.0F, 1.0F)) * Degrees;
}

}  // namespace

namespace motion {

void AxisCheck::start()
{
    *this = {};
}

void AxisCheck::finish(const Result& result)
{
    _results[static_cast<std::size_t>(_step)]      = result;
    _results[static_cast<std::size_t>(_step)].done = true;
    _step                                          = static_cast<Step>(static_cast<int>(_step) + 1);
    _waiting                                       = true;
    _still_seconds                                 = 0.0F;
}

bool AxisCheck::good() const
{
    return std::all_of(_results.begin(), _results.end(), [](const Result& result) { return result.good; });
}

void AxisCheck::update(const Sample& picture, float seconds)
{
    if (_step == Step::Done) {
        return;
    }
    const Vector& force = picture.acceleration;
    const Vector& rate  = picture.rotation;
    const float fastest = std::max({std::abs(rate.x), std::abs(rate.y), std::abs(rate.z)});

    if (_waiting) {
        if (fastest > StillRate || std::abs(force.z) < 0.85F || std::hypot(force.x, force.y) > 0.25F) {
            _still_seconds = 0.0F;
        }
        if (_still_seconds <= 0.0F) {
            _sum          = {};
            _rotation_sum = {};
            _count        = 0;
        }
        _still_seconds += seconds;
        _sum          = {_sum.x + force.x, _sum.y + force.y, _sum.z + force.z};
        _rotation_sum = {_rotation_sum.x + rate.x, _rotation_sum.y + rate.y, _rotation_sum.z + rate.z};
        ++_count;
        if (_still_seconds < FlatSeconds) {
            return;
        }
        const float count = static_cast<float>(_count);
        _bias             = {_rotation_sum.x / count, _rotation_sum.y / count, _rotation_sum.z / count};
        _turned           = {};
        _still_seconds    = 0.0F;
        _waiting          = false;
        if (_step == Step::Flat) {
            Result result;
            result.value = _sum.z / count;
            result.good  = std::abs(result.value - 1.0F) < WeightTolerance;
            finish(result);
            // Already flat.
            _waiting = false;
        }
        return;
    }

    _turned.x += (rate.x - _bias.x) * seconds;
    _turned.y += (rate.y - _bias.y) * seconds;
    _turned.z += (rate.z - _bias.z) * seconds;
    _still_seconds = fastest < HeldRate ? _still_seconds + seconds : 0.0F;
    if (_still_seconds < HeldSeconds) {
        return;
    }

    const float right = raised(force.x);
    const float near  = raised(force.y);
    Result result;
    if (_step == Step::TurnClockwise) {
        if (std::abs(_turned.z) < TurnedDegrees) {
            return;
        }
        result.value = -_turned.z;
        result.good  = result.value > QuarterMinimum && result.value < QuarterMaximum;
        finish(result);
        return;
    }
    if (std::max(std::abs(right), std::abs(near)) < RaisedDegrees) {
        return;
    }
    // Raising the right side turns around y, raising the near side turns around x the other way.
    const bool is_right = _step == Step::RaiseRight;
    result.value        = is_right ? right : near;
    result.other        = is_right ? near : right;
    result.gyroscope    = is_right ? _turned.y : -_turned.x;
    result.good         = result.value > RaisedDegrees && std::abs(result.other) < OtherTolerance &&
                  std::abs(result.gyroscope - result.value) < RaiseTolerance;
    finish(result);
}

}  // namespace motion
