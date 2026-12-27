/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// The frequencies of a sound, in bands that are equally wide for the ear. No dependency on the microphone.
namespace spectrum {

inline constexpr std::size_t WindowSize = 1024;
inline constexpr std::size_t BandCount  = 22;
inline constexpr float LowestHertz      = 60.0F;
inline constexpr float HighestHertz     = 10000.0F;
inline constexpr float QuietDecibels    = -72.0F;
inline constexpr float LoudDecibels     = -12.0F;

class Analyzer {
public:
    explicit Analyzer(std::uint32_t sampleRate);

    // WindowSize samples.
    void analyze(const std::int16_t* samples);

    // From 0 to 1, between the quiet and the loud level.
    const std::array<float, BandCount>& bands() const
    {
        return _bands;
    }
    // Of the strongest frequency. Zero in silence.
    float strongest() const
    {
        return _strongest;
    }

private:
    void transform();

    float _rate;
    std::vector<float> _window;
    std::vector<float> _real;
    std::vector<float> _imaginary;
    std::vector<float> _cosines;
    std::vector<float> _sines;
    // First bin of each band, and the end of the last one.
    std::array<std::size_t, BandCount + 1> _edges{};
    std::array<float, BandCount> _bands{};
    float _strongest = 0.0F;
};

}  // namespace spectrum
