/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cmath>
#include <cstdint>
#include <hal/hal.h>

namespace motion {

// Tells when the device is shaken, once every half second at most.
class ShakeTrigger {
public:
    void wait(std::uint32_t now)
    {
        _allowed_at = now + CooldownMs;
    }

    bool update(std::uint32_t now)
    {
        if (now - _read_at < IntervalMs) {
            return false;
        }
        _read_at = now;
        if (!GetHAL().updateImuData() || static_cast<std::int32_t>(now - _allowed_at) < 0) {
            return false;
        }
        const auto& imu = GetHAL().getImuData();
        return std::sqrt(imu.accelX * imu.accelX + imu.accelY * imu.accelY + imu.accelZ * imu.accelZ) >
               1.0F + Threshold;
    }

private:
    static constexpr std::uint32_t IntervalMs = 16;
    static constexpr std::uint32_t CooldownMs = 500;
    // Difference from the 1 g measured at rest.
    static constexpr float Threshold = 0.8F;

    std::uint32_t _read_at    = 0;
    std::uint32_t _allowed_at = 0;
};

}  // namespace motion
