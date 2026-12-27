/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

// Invented sounds in a quiet room. CHAIN_CAPTAIN_SIMU_NOISE=failed has no microphone, and a number is the frequency in
// hertz of a note that is always played.

namespace {

bool active              = false;
std::uint32_t started_at = 0;

}  // namespace

bool Hal::startSoundMeter()
{
    const char* noise = std::getenv("CHAIN_CAPTAIN_SIMU_NOISE");
    if (noise != nullptr && std::atof(noise) <= 0.0) {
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

bool Hal::recentSound(std::int16_t* samples, std::size_t count) const
{
    const double end = static_cast<double>(GetHAL().millis() - started_at) / 1000.0;
    if (!active || end < 0.4) {
        return false;
    }
    const char* noise  = std::getenv("CHAIN_CAPTAIN_SIMU_NOISE");
    const double hertz = noise != nullptr ? std::atof(noise) : 110.0 * std::exp2(std::floor(std::fmod(end, 8.0)) / 4.0);
    const double rate  = GetHAL().getAudioSampleRate();
    for (std::size_t index = 0; index < count; ++index) {
        const double time = end - static_cast<double>(count - index) / rate;
        double value      = 0.0;
        // A string with some harmonics.
        for (int harmonic = 1; harmonic <= 6; ++harmonic) {
            value += std::sin(6.283185307 * hertz * harmonic * time) / (harmonic * harmonic);
        }
        samples[index] = static_cast<std::int16_t>(value * 5000.0) + static_cast<std::int16_t>(std::rand() % 60 - 30);
    }
    return true;
}
