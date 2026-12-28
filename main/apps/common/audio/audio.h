/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "source.h"

namespace audio {

inline constexpr std::size_t PcmWaveformPointCount = 9;
using PcmWaveform                                  = std::array<std::uint8_t, PcmWaveformPointCount>;

enum class UiSfx : std::uint8_t {
    Navigate,
    Confirm,
    Back,
    Boundary,
};

enum class EffectShape : std::uint8_t {
    Sine,
    Triangle,
    Square,
    // The frequency gives its color: low is a rumble, high is a hiss.
    Noise,
};

// Sound of a game. Up to EffectCount play together: another one takes the place of the oldest.
struct Effect {
    EffectShape shape = EffectShape::Sine;
    float from        = 440.0F;
    float to          = 440.0F;
    float seconds     = 0.1F;
    float volume      = 0.3F;
    float delay       = 0.0F;
};

inline constexpr std::size_t EffectCount = 6;

// Of the recordings too: they are only played at this one.
inline constexpr std::uint32_t UsualSampleRate = 22050;

void initialize(std::uint32_t sampleRate);
// A higher one for higher tones. Whoever changes it gives the usual one back.
bool use_sample_rate(std::uint32_t sampleRate);
void shutdown();
void set_output_volume(int volume);
void set_output_muted(bool muted);

void play_ui_sfx(UiSfx sound);
void play_note(std::uint8_t midiNote, float durationSec = 0.03F, float volumeScale = 0.5F);
void play_tone(int frequency, float durationSec = 0.02F, float volumeScale = 0.5F);
void play_effect(const Effect& effect);
// Nothing is playing or waiting to be played.
bool quiet();
// Also ends the effects.
void stop();
void play_pcm(const std::vector<std::int16_t>& samples);
// Adds samples after those still to be played.
void append_pcm(const std::vector<std::int16_t>& samples);
std::size_t pcm_remaining();
void stop_pcm();
bool pcm_playing();
PcmWaveform pcm_waveform();

// Plays until another one, or nothing, takes its place. The other sounds are heard above it.
void set_source(std::shared_ptr<Source> source);
// Silent meanwhile: something more important has to be heard.
void pause_source(bool paused);

void render(std::int16_t* output, std::size_t sampleCount);

}  // namespace audio
