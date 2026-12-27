/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace hal {

// From the voltage of a lithium cell to what is left of it. It falls quickly at both ends and slowly in the middle.
inline float batteryPercent(float millivolts)
{
    struct Point {
        float millivolts;
        float percent;
    };
    // The usual curve of a cell that is hardly working.
    constexpr std::array<Point, 12> Curve = {{
        {3300.0F, 0.0F},
        {3610.0F, 5.0F},
        {3690.0F, 10.0F},
        {3730.0F, 20.0F},
        {3770.0F, 30.0F},
        {3800.0F, 40.0F},
        {3840.0F, 50.0F},
        {3870.0F, 60.0F},
        {3950.0F, 70.0F},
        {4020.0F, 80.0F},
        {4110.0F, 90.0F},
        {4180.0F, 100.0F},
    }};
    if (millivolts <= Curve.front().millivolts) {
        return 0.0F;
    }
    for (std::size_t index = 1; index < Curve.size(); ++index) {
        const Point& low  = Curve[index - 1];
        const Point& high = Curve[index];
        if (millivolts < high.millivolts) {
            return low.percent +
                   (high.percent - low.percent) * (millivolts - low.millivolts) / (high.millivolts - low.millivolts);
        }
    }
    return 100.0F;
}

// The level to show. A wrong reading leaves the last one, and the light or the speaker do not make it jump.
class BatteryGauge {
public:
    // Zero millivolts are a reading that failed.
    int update(std::uint32_t millivolts, std::uint32_t now)
    {
        if (millivolts == 0) {
            return _level;
        }
        const auto value            = static_cast<float>(millivolts);
        const std::uint32_t elapsed = now - _read_at;
        const bool first            = !_known || elapsed >= ForgetMs;
        _known                      = true;
        _read_at                    = now;
        _millivolts += (value - _millivolts) * (first ? 1.0F : std::min(1.0F, static_cast<float>(elapsed) / SettleMs));
        const int level = static_cast<int>(std::lround(batteryPercent(_millivolts)));
        if (first || level == 0 || level == 100 || std::abs(level - _level) >= SmallestStep) {
            _level = level;
        }
        return _level;
    }

private:
    static constexpr float SettleMs         = 8000.0F;
    static constexpr std::uint32_t ForgetMs = 60000;
    static constexpr int SmallestStep       = 2;

    float _millivolts      = 0.0F;
    std::uint32_t _read_at = 0;
    int _level             = 0;
    bool _known            = false;
};

}  // namespace hal
