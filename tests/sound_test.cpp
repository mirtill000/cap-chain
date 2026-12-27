/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_spectrum/spectrum.h>
#include <apps/app_tuner/pitch.h>
#include <apps/common/motion_game/random.h>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr std::uint32_t Rate = 22050;

// Harmonics as loud as the last argument says, and some noise.
std::vector<std::int16_t> soundOf(float hertz, float loudness, float noise, const std::vector<float>& harmonics,
                                  std::uint32_t seed)
{
    motion_game::Random random(seed);
    const double start = random.part();
    std::vector<std::int16_t> samples(tuner::WindowSize);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        double value = 0.0;
        for (std::size_t harmonic = 0; harmonic < harmonics.size(); ++harmonic) {
            value += static_cast<double>(harmonics[harmonic]) *
                     std::sin(6.283185307179586 * static_cast<double>(harmonic + 1) *
                              (static_cast<double>(hertz) * static_cast<double>(index) / Rate + start));
        }
        value += static_cast<double>(random.between(-noise, noise));
        samples[index] =
            static_cast<std::int16_t>(std::clamp(value * static_cast<double>(loudness), -1.0, 1.0) * 32000.0);
    }
    return samples;
}

void checkPitch()
{
    tuner::PitchFinder finder(Rate);
    // Some have a weak first harmonic, as the low strings heard by a small microphone.
    const std::vector<std::vector<float>> timbres = {
        {1.0F}, {1.0F, 0.5F, 0.3F, 0.2F}, {0.25F, 1.0F, 0.7F, 0.4F, 0.3F}, {0.6F, 0.2F, 0.8F, 0.1F, 0.4F}};
    float worst = 0.0F;
    int wrong   = 0;
    int tried   = 0;
    for (std::size_t timbre = 0; timbre < timbres.size(); ++timbre) {
        for (int midi = 28; midi <= 84; ++midi) {
            for (const float cents : {-30.0F, -4.0F, 0.0F, 17.0F}) {
                const float hertz = tuner::hertzOf(midi, 440.0F) * std::exp2(cents / 1200.0F);
                const auto sound =
                    soundOf(hertz, 0.2F, 0.05F, timbres[timbre], static_cast<std::uint32_t>(midi * 7 + 1));
                const auto found = finder.find(sound.data());
                ++tried;
                if (!found || std::abs(1200.0F * std::log2(*found / hertz)) > 5.0F) {
                    ++wrong;
                    std::printf("timbre %d midi %d: %.2f instead of %.2f\n", static_cast<int>(timbre), midi,
                                static_cast<double>(found.value_or(0.0F)), static_cast<double>(hertz));
                    continue;
                }
                worst           = std::max(worst, std::abs(1200.0F * std::log2(*found / hertz)));
                const auto note = tuner::nearestNote(*found, 440.0F);
                CHECK(note.midi == midi && std::abs(note.cents - cents) < 5.0F);
            }
        }
    }
    std::printf("%d of %d notes wrong, largest error %.2f cents\n", wrong, tried, static_cast<double>(worst));
    CHECK(wrong == 0);

    // Nothing in silence, nor in noise.
    CHECK(!finder.find(std::vector<std::int16_t>(tuner::WindowSize, 900).data()));
    int heard = 0;
    for (std::uint32_t seed = 1; seed < 60; ++seed) {
        heard += finder.find(soundOf(100.0F, 0.2F, 1.0F, {0.0F}, seed).data()) ? 1 : 0;
    }
    CHECK(heard == 0);

    CHECK(std::string(tuner::nameOf(40)) == "E" && tuner::octaveOf(40) == 2);
    CHECK(std::string(tuner::nameOf(61)) == "C#" && tuner::octaveOf(60) == 4);
    tuner::Note note;
    CHECK(tuner::nearestString(tuner::Instruments[1], 112.0F, 440.0F, note) == 1 && note.midi == 45);
    CHECK(std::abs(note.cents - 31.19F) < 0.1F);
}

void checkSpectrum()
{
    spectrum::Analyzer analyzer(Rate);
    std::size_t last = 0;
    for (float hertz = 70.0F; hertz < 9500.0F; hertz *= 1.13F) {
        analyzer.analyze(soundOf(hertz, 0.3F, 0.01F, {1.0F}, 5).data());
        const auto& bands = analyzer.bands();
        const auto high   = static_cast<std::size_t>(std::max_element(bands.begin(), bands.end()) - bands.begin());
        CHECK(high >= last);
        last = high;
        CHECK(bands[high] > 0.9F);
        CHECK(std::abs(analyzer.strongest() - hertz) < 6.0F);
    }
    CHECK(last >= spectrum::BandCount - 2);
    analyzer.analyze(std::vector<std::int16_t>(spectrum::WindowSize, 0).data());
    CHECK(analyzer.strongest() == 0.0F);
    CHECK(*std::max_element(analyzer.bands().begin(), analyzer.bands().end()) == 0.0F);
}

}  // namespace

int main()
{
    checkPitch();
    checkSpectrum();
    return finish();
}
