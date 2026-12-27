/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pitch.h"

#include <algorithm>
#include <cmath>

namespace {

// Of a sine, under which there is only the noise of the room.
constexpr float Silence = 0.004F;
// How different two periods may be. 0 is a perfect repetition.
constexpr float ClearNote = 0.15F;
constexpr float LastHope  = 0.30F;

float centsBetween(float hertz, float reference)
{
    return 1200.0F * std::log2(hertz / reference);
}

}  // namespace

namespace tuner {

PitchFinder::PitchFinder(std::uint32_t sampleRate)
    : _rate(static_cast<float>(sampleRate)),
      _shortest(static_cast<std::size_t>(_rate / HighestHertz)),
      _longest(std::min(static_cast<std::size_t>(_rate / LowestHertz), WindowSize / 2)),
      _sound(WindowSize),
      _difference(_longest + 2)
{
}

// The YIN method: the sound is compared with itself, later by a possible period.
std::optional<float> PitchFinder::find(const std::int16_t* samples)
{
    float mean = 0.0F;
    for (std::size_t index = 0; index < WindowSize; ++index) {
        mean += static_cast<float>(samples[index]);
    }
    mean /= static_cast<float>(WindowSize);
    float power = 0.0F;
    for (std::size_t index = 0; index < WindowSize; ++index) {
        _sound[index] = (static_cast<float>(samples[index]) - mean) / 32768.0F;
        power += _sound[index] * _sound[index];
    }
    if (std::sqrt(power / static_cast<float>(WindowSize)) < Silence) {
        return std::nullopt;
    }

    const std::size_t compared = WindowSize - _difference.size();
    float sum                  = 0.0F;
    _difference[0]             = 1.0F;
    for (std::size_t period = 1; period < _difference.size(); ++period) {
        float difference   = 0.0F;
        const float* first = _sound.data();
        const float* later = first + period;
        for (std::size_t index = 0; index < compared; ++index) {
            const float change = first[index] - later[index];
            difference += change * change;
        }
        sum += difference;
        _difference[period] = sum > 0.0F ? difference * static_cast<float>(period) / sum : 1.0F;
    }

    // The first deep valley: the later ones are its multiples.
    std::size_t best = 0;
    for (std::size_t period = std::max<std::size_t>(_shortest, 2); period <= _longest; ++period) {
        if (_difference[period] < ClearNote) {
            while (period < _longest && _difference[period + 1] < _difference[period]) {
                ++period;
            }
            best = period;
            break;
        }
    }
    if (best == 0) {
        const auto from = _difference.begin() + static_cast<std::ptrdiff_t>(std::max<std::size_t>(_shortest, 2));
        const auto low  = std::min_element(from, _difference.end() - 1);
        if (*low >= LastHope) {
            return std::nullopt;
        }
        best = static_cast<std::size_t>(low - _difference.begin());
    }

    // Many periods together are measured better than one.
    float period = refined(best);
    for (std::size_t count = 2;; count *= 2) {
        const float expected = period * static_cast<float>(count);
        const float reach    = period * 0.25F;
        if (expected + reach >= static_cast<float>(_longest)) {
            break;
        }
        const auto from = _difference.begin() + static_cast<std::ptrdiff_t>(expected - reach);
        const auto to   = _difference.begin() + static_cast<std::ptrdiff_t>(expected + reach) + 1;
        const auto low  = std::min_element(from, to);
        if (*low >= LastHope) {
            break;
        }
        period = refined(static_cast<std::size_t>(low - _difference.begin())) / static_cast<float>(count);
    }
    const float hertz = _rate / period;
    return hertz >= LowestHertz && hertz <= HighestHertz * 1.05F ? std::optional<float>(hertz) : std::nullopt;
}

// The bottom of the valley, between the samples.
float PitchFinder::refined(std::size_t period) const
{
    const float before = _difference[period - 1];
    const float middle = _difference[period];
    const float after  = _difference[period + 1];
    const float bend   = before - 2.0F * middle + after;
    const float move   = bend > 0.0F ? std::clamp(0.5F * (before - after) / bend, -0.5F, 0.5F) : 0.0F;
    return static_cast<float>(period) + move;
}

float hertzOf(int midi, float a4)
{
    return a4 * std::exp2(static_cast<float>(midi - 69) / 12.0F);
}

Note nearestNote(float hertz, float a4)
{
    Note note;
    note.midi  = static_cast<int>(std::lround(69.0F + 12.0F * std::log2(hertz / a4)));
    note.cents = centsBetween(hertz, hertzOf(note.midi, a4));
    return note;
}

const char* nameOf(int midi)
{
    constexpr std::array<const char*, 12> Names = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return Names[static_cast<std::size_t>((midi % 12 + 12) % 12)];
}

int octaveOf(int midi)
{
    return midi / 12 - 1;
}

std::size_t nearestString(const Instrument& instrument, float hertz, float a4, Note& note)
{
    std::size_t nearest = 0;
    for (std::size_t index = 0; index < instrument.strings; ++index) {
        const int midi    = instrument.notes[index];
        const float cents = centsBetween(hertz, hertzOf(midi, a4));
        if (index == 0 || std::abs(cents) < std::abs(note.cents)) {
            nearest = index;
            note    = {midi, cents};
        }
    }
    return nearest;
}

}  // namespace tuner
