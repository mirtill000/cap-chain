/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Voice-focused capture curve. The high-pass filter reduces breath and handling
// rumble, while compression lifts speech without allowing close-range air noise
// to dominate the recording.
inline constexpr float HighPassCutoffHz     = 120.0F;
inline constexpr float CompressorThreshold  = 0.02F;
inline constexpr float CompressorMakeupGain = 22.4F;
inline constexpr float CompressorCeiling    = 0.46F;
inline constexpr float CompressorAttackMs   = 4.0F;
inline constexpr float CompressorReleaseMs  = 160.0F;
inline constexpr float LimiterPeak          = 0.46F;

struct VoiceProcessor {
    float highPassAlpha  = 0.0F;
    float attackAlpha    = 0.0F;
    float releaseAlpha   = 0.0F;
    float previousInput  = 0.0F;
    float previousOutput = 0.0F;
    float envelope       = 0.0F;
    float gain           = CompressorMakeupGain;

    void reset(std::uint32_t sampleRate)
    {
        constexpr float Pi = 3.14159265358979323846F;
        const float rate   = static_cast<float>(sampleRate);
        highPassAlpha      = std::exp(-2.0F * Pi * HighPassCutoffHz / rate);
        attackAlpha        = std::exp(-1.0F / (rate * CompressorAttackMs / 1000.0F));
        releaseAlpha       = std::exp(-1.0F / (rate * CompressorReleaseMs / 1000.0F));
        previousInput      = 0.0F;
        previousOutput     = 0.0F;
        envelope           = 0.0F;
        gain               = CompressorMakeupGain;
    }

    void process(std::int16_t* samples, std::size_t count)
    {
        constexpr float SampleScale = 1.0F / 32768.0F;
        for (std::size_t index = 0; index < count; ++index) {
            const float input    = static_cast<float>(samples[index]) * SampleScale;
            const float filtered = highPassAlpha * (previousOutput + input - previousInput);
            previousInput        = input;
            previousOutput       = filtered;

            const float magnitude     = std::abs(filtered);
            const float envelopeAlpha = magnitude > envelope ? attackAlpha : releaseAlpha;
            envelope                  = envelopeAlpha * envelope + (1.0F - envelopeAlpha) * magnitude;

            float targetGain = CompressorMakeupGain;
            if (envelope > CompressorThreshold) {
                targetGain = CompressorCeiling / envelope;
            }

            // Pull gain down quickly for loud air bursts, then return slowly so
            // the noise floor does not pump between spoken syllables.
            const float gainAlpha = targetGain < gain ? attackAlpha : releaseAlpha;
            gain                  = gainAlpha * gain + (1.0F - gainAlpha) * targetGain;

            const float peakSafeGain = magnitude > 0.0F ? LimiterPeak / magnitude : CompressorMakeupGain;
            const float output       = filtered * std::min(gain, peakSafeGain);
            samples[index] = static_cast<std::int16_t>(std::clamp(std::lround(output * 32767.0F), -32768L, 32767L));
        }
    }
};
