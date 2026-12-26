/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <vector>

// The infrared types of main/hal/hal.h, without the hardware.
struct IrRawPulse {
    bool high                = false;
    std::uint32_t durationUs = 0;
};

struct IrRawSignal {
    std::uint32_t carrierFrequency = 38000;
    std::uint16_t dutyPermille     = 333;
    std::vector<IrRawPulse> pulses;
};
