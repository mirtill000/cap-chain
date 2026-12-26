/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <cstdlib>
#include <string_view>

// Two invented units. CHAIN_CAPTAIN_SIMU_I2C=none|low has no unit, or a line that stays low.

bool Hal::beginGroveI2c()
{
    return setPortPowerEnabled(true);
}

void Hal::endGroveI2c()
{
    setPortPowerEnabled(false);
}

GroveScan Hal::scanGroveI2c()
{
    delay(300);
    const char* configured      = std::getenv("CHAIN_CAPTAIN_SIMU_I2C");
    const std::string_view mode = configured == nullptr ? "" : configured;
    GroveScan scan;
    if (mode == "low") {
        scan.state = GroveState::LineLow;
    } else if (mode != "none") {
        scan.addresses = {0x44, 0x5A, 0x76};
    }
    return scan;
}
