/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Power of a sound, averaged over about an eighth of a second.
class SoundMeter {
public:
    static constexpr float Silence = -96.0F;

    void reset(std::uint32_t sampleRate)
    {
        _keep    = std::exp(-1.0F / (0.125F * static_cast<float>(sampleRate)));
        _center  = 0.0F;
        _power   = 0.0F;
        _started = false;
        // Below 20 Hz there is only the offset of the converter.
        _center_step = 1.0F - std::exp(-6.2832F * 20.0F / static_cast<float>(sampleRate));
    }

    void process(const std::int16_t* samples, std::size_t count)
    {
        for (std::size_t index = 0; index < count; ++index) {
            const float sample = static_cast<float>(samples[index]) / 32768.0F;
            if (!_started) {
                _started = true;
                _center  = sample;
            }
            _center += (sample - _center) * _center_step;
            const float value = sample - _center;
            _power            = value * value + (_power - value * value) * _keep;
        }
    }

    // A sine as loud as possible is -3 dB.
    float decibels() const
    {
        return std::max(Silence, 10.0F * std::log10(std::max(_power, 1.0e-12F)));
    }

private:
    float _keep        = 0.0F;
    float _center      = 0.0F;
    float _center_step = 0.0F;
    float _power       = 0.0F;
    bool _started      = false;
};
