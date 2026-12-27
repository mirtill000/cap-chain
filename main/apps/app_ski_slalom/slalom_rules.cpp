/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "slalom_rules.h"

#include <algorithm>
#include <cmath>

namespace ski_slalom {

namespace {

constexpr float Radians = 3.14159265F / 180.0F;

constexpr float FirstSpeed = 105.0F;
constexpr float LastSpeed  = 205.0F;
constexpr float RushPart   = 0.28F;
constexpr float SpeedRate  = 1.6F;
constexpr float TurnRate   = 6.5F;
// Going across, the skis brake.
constexpr float AcrossPart = 0.35F;

constexpr float FirstHalf = 34.0F;
constexpr float LastHalf  = 23.0F;
constexpr float FirstStep = 128.0F;
constexpr float LastStep  = 142.0F;
constexpr float GateReach = 68.0F;

constexpr int GatePoints   = 10;
constexpr int RowPoints    = 10;
constexpr int FinishPoints = 200;
constexpr int SparePoints  = 100;
// For each second less than these.
constexpr float SlowRun   = 110.0F;
constexpr int QuickPoints = 5;

constexpr float TreeStep   = 58.0F;
constexpr float TreeRoom   = 54.0F;
constexpr float Behind     = 110.0F;
constexpr float SkierWidth = 5.0F;

}  // namespace

void Rules::start(std::uint32_t seed)
{
    _random      = motion_game::Random(seed);
    _skier       = {};
    _skier.speed = FirstSpeed * 0.5F;
    _last        = {};
    _finish      = 0.0F;
    _time        = 0.0F;
    _fallen      = 0.0F;
    _made        = 0;
    _score       = 0;
    _row         = 0;
    _passed      = 0;
    _errors      = 0;
    _last_points = 0;
    _finished    = false;
    for (auto& gate : _gates) {
        gate = nextGate();
    }
    _last_tree = -60.0F;
    for (auto& tree : _trees) {
        plant(tree, _last_tree + TreeStep * _random.between(0.7F, 1.3F));
    }
}

Gate Rules::nextGate()
{
    Gate gate;
    if (_made >= CourseGates) {
        // Out of the course: nothing more to pass.
        gate.done = true;
        gate.y    = -1000.0F;
        return gate;
    }
    const float part = static_cast<float>(_made) / static_cast<float>(CourseGates - 1);
    const float step = FirstStep + (LastStep - FirstStep) * part;
    gate.half        = FirstHalf + (LastHalf - FirstHalf) * part;
    gate.y           = _made == 0 ? FirstGate : _last.y + step;
    gate.red         = _made % 2 == 0;
    // From side to side, more and more, but always within reach.
    const float width = 34.0F + (GateReach - 34.0F) * std::min(1.0F, part * 1.6F);
    const float side  = gate.red ? -1.0F : 1.0F;
    gate.x            = side * _random.between(width * 0.25F, width);
    if (_made > 0) {
        gate.x = std::clamp(gate.x, _last.x - step * 0.8F, _last.x + step * 0.8F);
    }
    ++_made;
    _last = gate;
    if (_made == CourseGates) {
        _finish = gate.y + 190.0F;
    }
    return gate;
}

// Where a good skier would be.
float Rules::pathAt(float y) const
{
    float before_x = _skier.x;
    float before_y = _skier.y;
    float best     = 1.0e9F;
    float after_x  = 0.0F;
    float after_y  = 0.0F;
    for (const auto& gate : _gates) {
        if (gate.y <= y && gate.y > before_y) {
            before_x = gate.x;
            before_y = gate.y;
        }
        if (gate.y > y && gate.y < best) {
            best    = gate.y;
            after_x = gate.x;
            after_y = gate.y;
        }
    }
    if (best > 1.0e8F || after_y <= before_y) {
        return before_x;
    }
    return before_x + (after_x - before_x) * std::clamp((y - before_y) / (after_y - before_y), 0.0F, 1.0F);
}

void Rules::plant(Tree& tree, float y)
{
    _last_tree       = y;
    tree             = {};
    tree.y           = y;
    tree.size        = _random.between(0.8F, 1.25F);
    const float path = pathAt(y);
    // On the wider side of the path, near the edge of the slope or in the middle.
    const float side = path > 0.0F ? -1.0F : 1.0F;
    const float room = HalfSlope - side * path - TreeRoom;
    tree.x           = path + side * (TreeRoom + _random.part() * std::max(0.0F, room - 4.0F));
    if (_random.part() < 0.35F) {
        tree.x = -side * (HalfSlope + _random.between(-2.0F, 6.0F));
        if (std::abs(tree.x - path) < TreeRoom) {
            tree.x = side * HalfSlope;
        }
    }
}

std::uint8_t Rules::step(float steer, float rush, float seconds)
{
    if (over()) {
        return 0;
    }
    _time += seconds;
    const float before = _skier.y;
    if (_fallen > 0.0F) {
        _fallen      = std::max(0.0F, _fallen - seconds);
        _skier.speed = 0.0F;
        _skier.angle *= std::exp(-4.0F * seconds);
        return 0;
    }
    const float wanted = std::clamp(steer, -1.0F, 1.0F) * LargestAngle;
    _skier.angle += (wanted - _skier.angle) * (1.0F - std::exp(-TurnRate * seconds));
    const float part   = std::min(1.0F, static_cast<float>(_passed) / static_cast<float>(CourseGates));
    const float across = 1.0F - AcrossPart * std::abs(std::sin(_skier.angle * Radians));
    const float pace =
        (FirstSpeed + (LastSpeed - FirstSpeed) * part) * (1.0F + RushPart * std::clamp(rush, -1.0F, 1.0F)) * across;
    _skier.speed += (pace - _skier.speed) * (1.0F - std::exp(-SpeedRate * seconds));
    _skier.x += _skier.speed * std::sin(_skier.angle * Radians) * 1.25F * seconds;
    _skier.y += _skier.speed * std::cos(_skier.angle * Radians) * seconds;
    _skier.x = std::clamp(_skier.x, -HalfSlope + SkierWidth, HalfSlope - SkierWidth);

    std::uint8_t events = checkGates();
    events |= checkTrees();
    for (auto& tree : _trees) {
        if (tree.y < _skier.y - Behind) {
            plant(tree, _last_tree + TreeStep * _random.between(0.7F, 1.3F));
        }
    }
    if (_finish > 0.0F && before < _finish && _skier.y >= _finish && _errors < AllowedErrors) {
        _finished = true;
        _last_points =
            FinishPoints + SparePoints * errorsLeft() + QuickPoints * static_cast<int>(std::max(0.0F, SlowRun - _time));
        _score += _last_points;
        events |= Finished;
    }
    return events;
}

std::uint8_t Rules::checkGates()
{
    std::uint8_t events = 0;
    for (auto& gate : _gates) {
        if (gate.y < _skier.y - Behind) {
            gate = nextGate();
        }
        if (gate.done || gate.y > _skier.y) {
            continue;
        }
        gate.done   = true;
        gate.passed = std::abs(_skier.x - gate.x) <= gate.half;
        if (gate.passed) {
            _last_points = GatePoints + std::min(_row, RowPoints);
            _score += _last_points;
            ++_row;
            ++_passed;
            events |= Passed;
        } else {
            _row = 0;
            ++_errors;
            events |= Missed;
        }
    }
    return events;
}

std::uint8_t Rules::checkTrees()
{
    for (auto& tree : _trees) {
        const float reach = TreeRadius * tree.size + SkierWidth;
        if (!tree.hit && std::hypot(tree.x - _skier.x, (tree.y - _skier.y) * 1.2F) < reach) {
            tree.hit = true;
            _fallen  = FallSeconds;
            _row     = 0;
            ++_errors;
            return Fallen;
        }
    }
    return 0;
}

}  // namespace ski_slalom
