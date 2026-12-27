/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "spectrum.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr float Pi = 3.14159265F;

}  // namespace

namespace spectrum {

Analyzer::Analyzer(std::uint32_t sampleRate)
    : _rate(static_cast<float>(sampleRate)),
      _window(WindowSize),
      _real(WindowSize),
      _imaginary(WindowSize),
      _cosines(WindowSize / 2),
      _sines(WindowSize / 2)
{
    constexpr auto Size = static_cast<float>(WindowSize);
    for (std::size_t index = 0; index < WindowSize; ++index) {
        // The Hann window. A sine as loud as possible gives 1.
        _window[index] = (0.5F - 0.5F * std::cos(2.0F * Pi * static_cast<float>(index) / Size)) * 4.0F / Size;
    }
    for (std::size_t index = 0; index < WindowSize / 2; ++index) {
        _cosines[index] = std::cos(2.0F * Pi * static_cast<float>(index) / Size);
        _sines[index]   = -std::sin(2.0F * Pi * static_cast<float>(index) / Size);
    }
    const float highest = std::min(HighestHertz, _rate * 0.48F);
    for (std::size_t edge = 0; edge <= BandCount; ++edge) {
        const float hertz =
            LowestHertz * std::pow(highest / LowestHertz, static_cast<float>(edge) / static_cast<float>(BandCount));
        const auto bin = static_cast<std::size_t>(std::lround(hertz * Size / _rate));
        // Each band has at least one bin: the first ones are a little wider.
        _edges[edge] = edge == 0 ? std::max<std::size_t>(bin, 1) : std::max(bin, _edges[edge - 1] + 1);
    }
}

// Radix 2, in place.
void Analyzer::transform()
{
    for (std::size_t index = 1, other = 0; index < WindowSize; ++index) {
        std::size_t bit = WindowSize / 2;
        for (; (other & bit) != 0; bit /= 2) {
            other ^= bit;
        }
        other ^= bit;
        if (index < other) {
            std::swap(_real[index], _real[other]);
        }
    }
    std::fill(_imaginary.begin(), _imaginary.end(), 0.0F);
    for (std::size_t size = 2; size <= WindowSize; size *= 2) {
        const std::size_t half = size / 2;
        const std::size_t step = WindowSize / size;
        for (std::size_t start = 0; start < WindowSize; start += size) {
            for (std::size_t index = 0; index < half; ++index) {
                const float cosine = _cosines[index * step];
                const float sine   = _sines[index * step];
                const auto first   = start + index;
                const auto second  = first + half;
                const float real   = _real[second] * cosine - _imaginary[second] * sine;
                const float other  = _real[second] * sine + _imaginary[second] * cosine;
                _real[second]      = _real[first] - real;
                _imaginary[second] = _imaginary[first] - other;
                _real[first] += real;
                _imaginary[first] += other;
            }
        }
    }
}

void Analyzer::analyze(const std::int16_t* samples)
{
    for (std::size_t index = 0; index < WindowSize; ++index) {
        _real[index] = static_cast<float>(samples[index]) / 32768.0F * _window[index];
    }
    transform();

    const auto power = [this](std::size_t bin) { return _real[bin] * _real[bin] + _imaginary[bin] * _imaginary[bin]; };
    std::size_t peak = 0;
    float highest    = 0.0F;
    for (std::size_t band = 0; band < BandCount; ++band) {
        float strongest = 0.0F;
        for (std::size_t bin = _edges[band]; bin < _edges[band + 1] && bin < WindowSize / 2; ++bin) {
            const float value = power(bin);
            strongest         = std::max(strongest, value);
            if (value > highest) {
                highest = value;
                peak    = bin;
            }
        }
        const float decibels = 10.0F * std::log10(std::max(strongest, 1.0e-12F));
        _bands[band]         = std::clamp((decibels - QuietDecibels) / (LoudDecibels - QuietDecibels), 0.0F, 1.0F);
    }
    _strongest = 0.0F;
    if (10.0F * std::log10(std::max(highest, 1.0e-12F)) > QuietDecibels + 12.0F) {
        // Between the bins.
        const float before = std::sqrt(power(peak - 1));
        const float middle = std::sqrt(highest);
        const float after  = std::sqrt(power(peak + 1));
        const float bend   = before - 2.0F * middle + after;
        const float move   = bend < 0.0F ? std::clamp(0.5F * (before - after) / bend, -0.5F, 0.5F) : 0.0F;
        _strongest         = (static_cast<float>(peak) + move) * _rate / static_cast<float>(WindowSize);
    }
}

}  // namespace spectrum
