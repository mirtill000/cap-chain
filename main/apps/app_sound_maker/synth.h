/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/audio/source.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

// Endless sounds, calculated while they play. No dependency on the hardware.
namespace sound_maker {

enum class Sound : std::uint8_t {
    Tone,
    // A plain tone that few people hear, or nobody.
    Ultrasound,
    White,
    Pink,
    Rain,
    Waves,
    Wind,
    Fire,
    Brown,
    // From low to high in ten seconds, again and again.
    Sweep,
    Count,
};

enum class Shape : std::uint8_t {
    Sine,
    Triangle,
    Square,
    Saw,
    Count,
};

// The codec takes 48000 samples per second: nothing above 24000 Hz can come out, and a margin is needed.
inline constexpr std::uint32_t HighRate = 48000;

struct Range {
    float lowest;
    float highest;
};
inline constexpr Range ToneRange       = {20.0F, 18000.0F};
inline constexpr Range UltrasoundRange = {18000.0F, 22000.0F};

inline constexpr bool isTone(Sound sound)
{
    return sound == Sound::Tone || sound == Sound::Ultrasound;
}
// The noises sound right only at the usual rate, for which their filters are made.
inline constexpr bool needsHighRate(Sound sound)
{
    return isTone(sound) || sound == Sound::Sweep;
}

// The settings can change at any time: the sound follows them without clicks.
class Synth : public audio::Source {
public:
    explicit Synth(std::uint32_t sample_rate, std::uint32_t seed = 1);

    void setSound(Sound sound)
    {
        _sound = sound;
    }
    void setShape(Shape shape)
    {
        _shape = shape;
    }
    void setFrequency(float frequency)
    {
        _frequency = frequency;
    }
    // From 0 to 1.
    void setLevel(float level)
    {
        _level = level;
    }
    // It ends by itself after these seconds, more and more softly. 0 is never.
    void play(std::uint32_t seconds);
    void stop()
    {
        _wanted = false;
    }

    std::uint32_t rate() const
    {
        return static_cast<std::uint32_t>(_rate);
    }
    // Not asked to stop, and not ended.
    bool wanted() const
    {
        return _wanted;
    }
    // Until the end, or 0 without one.
    std::uint32_t secondsLeft() const;
    // Of the sweep.
    float currentFrequency() const
    {
        return _shown_frequency;
    }

    // The loudest since the last time, from 0 to 1.
    float takePeak()
    {
        return _peak.exchange(0.0F);
    }

    void render(std::int16_t* output, std::size_t count) override;
    bool playing() const override
    {
        return _wanted || _audible;
    }

private:
    // Goes slowly from one random value to the next, from 0 to 1.
    struct Drift {
        float from  = 0.5F;
        float to    = 0.5F;
        float part  = 1.0F;
        float speed = 0.0F;
    };
    struct Drop {
        float phase = 0.0F;
        float step  = 0.0F;
        float level = 0.0F;
        float decay = 0.0F;
    };

    float noise();
    float chance();
    float drift(Drift& drift, float shortest, float longest);
    float pink();
    float brown();
    float tone(float frequency);
    float sweep();
    float rain();
    float waves();
    float wind();
    float fire();
    float sample(Sound sound);
    void forget();

    const float _rate;
    std::atomic<Sound> _sound{Sound::Tone};
    std::atomic<Shape> _shape{Shape::Sine};
    std::atomic<float> _frequency{440.0F};
    std::atomic<float> _level{0.5F};
    std::atomic<bool> _wanted{false};
    std::atomic<bool> _audible{false};
    // Seconds asked by play() plus one, until the task of the audio takes them.
    std::atomic<std::uint32_t> _asked{0};
    std::atomic<bool> _endless{true};
    std::atomic<std::uint32_t> _samples_left{0};
    std::atomic<float> _shown_frequency{440.0F};
    std::atomic<float> _peak{0.0F};

    // Only for the task of the audio.
    Sound _current = Sound::Tone;
    float _gain    = 0.0F;
    bool _fresh    = false;
    std::uint32_t _random;
    std::uint32_t _phase = 0;
    float _smooth        = 440.0F;
    float _sweep_part    = 0.0F;
    std::array<float, 3> _pink{};
    float _brown = 0.0F;
    std::array<float, 3> _low{};
    float _swell       = 0.0F;
    float _swell_speed = 0.0F;
    std::array<float, 4> _band{};
    std::array<Drift, 2> _drifts{};
    std::array<Drop, 8> _drops{};
    std::size_t _next_drop = 0;
};

// Steps of the arrows for the tone.
enum class Step : std::uint8_t {
    Notes,
    One,
    Ten,
    Hundred,
    Count,
};

// To the next note, or by some hertz. Always within the limits.
float stepped(float frequency, Step step, int change, const Range& range);
// The nearest one, from 0 (C-1) to 127.
int nearestNote(float frequency);
float noteFrequency(int note);

}  // namespace sound_maker
