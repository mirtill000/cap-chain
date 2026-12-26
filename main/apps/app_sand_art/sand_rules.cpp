/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sand_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Pi          = 3.14159265F;
constexpr std::uint8_t Wall = 255;
// Cells in each step, falling freely.
constexpr float FallSpeed   = 2.0F;
constexpr int SpoutRadius   = 3;
constexpr int GrainsPerStep = 4;
constexpr int BlockedSteps  = 40;
constexpr int ShakingSteps  = 24;
// A grain goes down, or slides to a side that is not further than this from down, in turns of 45 degrees.
constexpr float Steepest = 1.2F;

// Clockwise from the right, with y down.
constexpr std::array<int, 8> StepX = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::array<int, 8> StepY = {0, 1, 1, 1, 0, -1, -1, -1};

}  // namespace

namespace sand_art {

void Rules::start(std::uint32_t seed)
{
    _random = seed != 0 ? seed : 1;
    _cells.fill(0);
    for (int index = 0; index < Stride; ++index) {
        for (const int cell : {index, (Stride - 1) * Stride + index, index * Stride, index * Stride + Stride - 1}) {
            _cells[static_cast<std::size_t>(cell)] = Wall;
        }
    }
    _direction = 2.0F;
    _strength  = 0.0F;
    _passes    = 0.0F;
    _spout_x   = GridSize / 2.0F;
    _spout_y   = 0.0F;
    _color     = 0;
    _grains    = 0;
    _shaking   = 0;
    _blocked   = 0;
    _quiet     = 0;
    _pouring   = false;
    _flat      = true;
}

std::uint32_t Rules::random()
{
    _random ^= _random << 13U;
    _random ^= _random >> 17U;
    _random ^= _random << 5U;
    return _random;
}

void Rules::setGravity(float x, float y)
{
    _strength = std::min(1.0F, std::hypot(x, y));
    // Not at the same angle, or it would start and stop at each tremble of the hand.
    _flat = _strength < (_flat ? LeastGravity * 1.3F : LeastGravity);
    if (_flat) {
        return;
    }
    float direction = std::atan2(y, x) * 4.0F / Pi;
    if (direction < 0.0F) {
        direction += 8.0F;
    }
    // Sand at rest wakes up only for a real change.
    if (std::abs(std::remainder(direction - _direction, 8.0F)) > 0.06F || _quiet < QuietPasses) {
        if (_quiet >= QuietPasses) {
            _quiet = 0;
        }
        _direction = direction;
    }
}

void Rules::chooseColor(int direction)
{
    _color = (_color + direction + ColorCount) % ColorCount;
}

void Rules::pour(bool on)
{
    _pouring = on && _shaking == 0;
    _blocked = 0;
}

void Rules::shake()
{
    if (_grains > 0 && _shaking == 0) {
        _shaking = ShakingSteps;
        _pouring = false;
    }
}

// Opposite to gravity. Leaning a little already moves it along the side.
void Rules::moveSpout()
{
    const float up       = _direction + 4.0F;
    const float side     = std::round(up / 2.0F) * 2.0F;
    const float along    = std::sin((up - side) * Pi / 2.0F);
    const int direction  = static_cast<int>(side) % 8;
    constexpr float Half = GridSize / 2.0F;
    const auto x         = static_cast<float>(StepX[static_cast<std::size_t>(direction)]);
    const auto y         = static_cast<float>(StepY[static_cast<std::size_t>(direction)]);
    const float goal_x   = Half + (x - y * along) * Half;
    const float goal_y   = Half + (y + x * along) * Half;
    _spout_x += (goal_x - _spout_x) * 0.15F;
    _spout_y += (goal_y - _spout_y) * 0.15F;
}

bool Rules::pourGrains()
{
    bool poured = false;
    for (int count = 0; count < GrainsPerStep; ++count) {
        const std::uint32_t value = random();
        const int x =
            std::clamp(static_cast<int>(_spout_x) + static_cast<int>(value % (SpoutRadius * 2 + 1)) - SpoutRadius, 0,
                       GridSize - 1);
        const int y = std::clamp(
            static_cast<int>(_spout_y) + static_cast<int>((value >> 8U) % (SpoutRadius * 2 + 1)) - SpoutRadius, 0,
            GridSize - 1);
        auto& cell = _cells[static_cast<std::size_t>((y + 1) * Stride + x + 1)];
        if (cell == 0) {
            cell   = static_cast<std::uint8_t>(1U + static_cast<unsigned>(_color * ShadeCount) +
                                               (value >> 16U) % ShadeCount);
            poured = true;
            ++_grains;
        }
    }
    return poured;
}

void Rules::throwSome()
{
    for (int y = 1; y <= GridSize; ++y) {
        for (int x = 1; x <= GridSize; ++x) {
            auto& cell = _cells[static_cast<std::size_t>(y * Stride + x)];
            if (cell != 0 && (_shaking == 1 || random() % 8U == 0U)) {
                cell = 0;
                --_grains;
            }
        }
    }
}

bool Rules::fall()
{
    // The directions a grain can take now, the nearest to gravity first.
    std::array<int, 3> steps = {};
    std::size_t count        = 0;
    const int nearest        = static_cast<int>(std::lround(_direction));
    const float beside       = _direction - static_cast<float>(nearest);
    const int second         = beside >= 0.0F ? 1 : -1;
    for (const int turn : {0, second, -second}) {
        const auto direction = static_cast<std::size_t>((nearest + turn + 8) % 8);
        if (std::abs(static_cast<float>(turn) - beside) <= Steepest) {
            steps[count++] = StepY[direction] * Stride + StepX[direction];
        }
    }
    // The second one is taken more often the nearer it is, so that a grain in the air follows any angle.
    const auto turned = static_cast<std::uint32_t>(std::abs(beside) * 65536.0F);
    const bool level  = std::abs(beside) < 0.05F;

    // From the lower side: each grain moves once, to a place that was already looked at.
    const float radians  = _direction * Pi / 4.0F;
    const float x        = std::cos(radians);
    const float y        = std::sin(radians);
    const bool by_rows   = std::abs(y) >= std::abs(x);
    const int row_step   = y >= 0.0F ? -Stride : Stride;
    const int cell_step  = x >= 0.0F ? -1 : 1;
    const int outer_step = by_rows ? row_step : cell_step;
    const int inner_step = by_rows ? cell_step : row_step;
    int line             = (y >= 0.0F ? GridSize : 1) * Stride + (x >= 0.0F ? GridSize : 1);
    bool moved           = false;
    for (int outer = 0; outer < GridSize; ++outer, line += outer_step) {
        std::uint8_t* cell = _cells.data() + line;
        for (int inner = 0; inner < GridSize; ++inner, cell += inner_step) {
            if (*cell == 0) {
                continue;
            }
            const bool first = cell[steps[0]] == 0;
            const bool other = count > 1 && cell[steps[1]] == 0;
            const bool last  = count > 2 && cell[steps[2]] == 0;
            if (!first && !other && !last) {
                continue;
            }
            const std::uint32_t value = random();
            int step                  = 0;
            if (first && !(other && (value & 0xFFFFU) < turned)) {
                step = steps[0];
            } else if (other && last && level) {
                step = steps[(value >> 16U) % 2U == 0U ? 1 : 2];
            } else if (other) {
                step = steps[1];
            } else {
                step = steps[2];
            }
            cell[step] = *cell;
            *cell      = 0;
            moved      = true;
        }
    }
    return moved;
}

std::uint8_t Rules::step()
{
    std::uint8_t events = NoEvent;
    if (_shaking > 0) {
        throwSome();
        if (--_shaking == 0) {
            events |= Emptied;
        }
        _quiet = 0;
    }
    if (_flat) {
        return events;
    }
    moveSpout();
    if (_pouring) {
        _blocked = pourGrains() ? 0 : _blocked + 1;
        _quiet   = 0;
        if (_blocked >= BlockedSteps) {
            _pouring = false;
            events |= Blocked;
        }
    }
    _passes += FallSpeed * std::min(1.0F, 0.3F + _strength);
    while (_passes >= 1.0F) {
        _passes -= 1.0F;
        if (_quiet < QuietPasses) {
            _quiet = fall() ? 0 : _quiet + 1;
        }
    }
    return events;
}

}  // namespace sand_art
