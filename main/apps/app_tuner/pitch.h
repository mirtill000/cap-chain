/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Finds the note of a sound. No dependency on the microphone.
namespace tuner {

inline constexpr std::size_t WindowSize = 2048;
// From a bass with five strings to a violin.
inline constexpr float LowestHertz  = 29.0F;
inline constexpr float HighestHertz = 1400.0F;

class PitchFinder {
public:
    explicit PitchFinder(std::uint32_t sampleRate);

    // WindowSize samples. Nothing in silence or without a clear note.
    std::optional<float> find(const std::int16_t* samples);

private:
    float refined(std::size_t period) const;

    float _rate;
    std::size_t _shortest;
    std::size_t _longest;
    std::vector<float> _sound;
    std::vector<float> _difference;
};

struct Note {
    // 69 is the A of the middle.
    int midi    = 69;
    float cents = 0.0F;
};

float hertzOf(int midi, float a4);
Note nearestNote(float hertz, float a4);
// Such as "C#".
const char* nameOf(int midi);
int octaveOf(int midi);

struct Instrument {
    const char* name;
    std::size_t strings;
    std::array<std::uint8_t, 6> notes;
};

// The first one takes every note.
inline constexpr std::array<Instrument, 5> Instruments = {{
    {"Any note", 0, {}},
    {"Guitar", 6, {40, 45, 50, 55, 59, 64}},
    {"Bass", 4, {28, 33, 38, 43}},
    {"Ukulele", 4, {67, 60, 64, 69}},
    {"Violin", 4, {55, 62, 69, 76}},
}};

// Index of the nearest string, and the distance from it in the cents of the note.
std::size_t nearestString(const Instrument& instrument, float hertz, float a4, Note& note);

}  // namespace tuner
