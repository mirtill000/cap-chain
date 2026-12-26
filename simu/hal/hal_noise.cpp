/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

// Invented sounds in a quiet room. CHAIN_CAPTAIN_SIMU_NOISE=failed has no microphone.

namespace {

bool active              = false;
std::uint32_t started_at = 0;

}  // namespace

bool Hal::startSoundMeter()
{
    if (std::getenv("CHAIN_CAPTAIN_SIMU_NOISE") != nullptr) {
        return false;
    }
    active     = true;
    started_at = millis();
    return true;
}

void Hal::stopSoundMeter()
{
    active = false;
}

bool Hal::soundLevel(float& decibels) const
{
    const float seconds = static_cast<float>(GetHAL().millis() - started_at) / 1000.0F;
    // Someone speaks for three seconds out of seven.
    const float phase = std::fmod(seconds, 7.0F);
    const float voice = phase > 3.0F && phase < 6.0F ? 22.0F + 6.0F * std::sin(seconds * 9.0F) : 0.0F;
    decibels          = -62.0F + 1.2F * std::sin(seconds * 5.0F) + voice;
    return active && seconds > 0.3F;
}
