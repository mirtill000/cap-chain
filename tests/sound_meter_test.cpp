/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <hal/sound_meter.h>
#include <random>
#include <vector>

namespace {

constexpr std::uint32_t Rate = 22050;

float measure(float amplitude, float frequency, float offset, float seconds = 1.0F)
{
    std::vector<std::int16_t> samples(static_cast<std::size_t>(seconds * Rate));
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const double angle = 6.283185307 * frequency * static_cast<double>(index) / Rate;
        samples[index]     = static_cast<std::int16_t>(std::lround(offset + amplitude * std::sin(angle)));
    }
    SoundMeter meter;
    meter.reset(Rate);
    meter.process(samples.data(), samples.size());
    return meter.decibels();
}

}  // namespace

int main()
{
    CHECK_NEAR(measure(32767.0F, 1000.0F, 0.0F), -3.01, 0.1);
    // Twice the amplitude is 6 dB more.
    for (const float amplitude : {100.0F, 400.0F, 3000.0F}) {
        CHECK_NEAR(measure(amplitude * 2, 440.0F, 0.0F) - measure(amplitude, 440.0F, 0.0F), 6.02, 0.1);
    }
    // The offset does not count.
    CHECK_NEAR(measure(500.0F, 440.0F, 3000.0F), measure(500.0F, 440.0F, 0.0F), 0.1);
    CHECK_NEAR(measure(0.0F, 440.0F, 3000.0F), SoundMeter::Silence, 0.01);

    // Pieces of any size give the same value.
    std::mt19937 generator(1);
    std::vector<std::int16_t> samples(Rate);
    for (auto& sample : samples) {
        sample = static_cast<std::int16_t>(static_cast<int>(generator() % 4001U) - 2000);
    }
    SoundMeter whole;
    SoundMeter pieces;
    whole.reset(Rate);
    pieces.reset(Rate);
    whole.process(samples.data(), samples.size());
    for (std::size_t first = 0; first < samples.size(); first += 256) {
        pieces.process(samples.data() + first, std::min<std::size_t>(256, samples.size() - first));
    }
    CHECK_NEAR(whole.decibels(), pieces.decibels(), 0.0001);
    // Even noise up to 2000: its power is a third of the square.
    CHECK_NEAR(whole.decibels(), 20.0 * std::log10(2000.0 / 32768.0 / std::sqrt(3.0)), 0.5);

    // It follows a sound that ends.
    const std::vector<std::int16_t> silence(Rate / 2, 0);
    whole.process(silence.data(), silence.size());
    CHECK(whole.decibels() < pieces.decibels() - 15.0F);
    return finish();
}
