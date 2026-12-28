/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "synth.h"

#include <algorithm>
#include <cmath>

namespace sound_maker {

namespace {

constexpr float Pi = 3.14159265F;

constexpr float GainSeconds  = 0.03F;
constexpr float SlideSeconds = 0.012F;
constexpr float Silence      = 0.0005F;
constexpr float FadeSeconds  = 20.0F;

constexpr float SweepSeconds = 10.0F;
constexpr float SweepFrom    = 100.0F;
constexpr float SweepTo      = 18000.0F;

// Removes the step that a wave has where it jumps: without this, high square and saw tones sound out of tune.
float edge(float position, float step)
{
    if (position < step) {
        const float part = position / step;
        return part + part - part * part - 1.0F;
    }
    if (position > 1.0F - step) {
        const float part = (position - 1.0F) / step;
        return part * part + part + part + 1.0F;
    }
    return 0.0F;
}

}  // namespace

Synth::Synth(std::uint32_t sample_rate, std::uint32_t seed)
    : _rate(static_cast<float>(sample_rate)), _random(seed != 0 ? seed : 1)
{
}

void Synth::play(std::uint32_t seconds)
{
    _asked  = seconds + 1U;
    _wanted = true;
}

std::uint32_t Synth::secondsLeft() const
{
    if (const std::uint32_t asked = _asked; asked != 0) {
        return asked - 1U;
    }
    return _endless ? 0 : static_cast<std::uint32_t>(std::ceil(static_cast<float>(_samples_left) / _rate));
}

float Synth::noise()
{
    _random ^= _random << 13U;
    _random ^= _random >> 17U;
    _random ^= _random << 5U;
    return static_cast<float>(static_cast<std::int32_t>(_random)) / 2147483648.0F;
}

float Synth::chance()
{
    return noise() * 0.5F + 0.5F;
}

float Synth::drift(Drift& drift, float shortest, float longest)
{
    drift.part += drift.speed;
    if (drift.part >= 1.0F) {
        drift.part  = 0.0F;
        drift.from  = drift.to;
        drift.to    = chance();
        drift.speed = 1.0F / (_rate * (shortest + (longest - shortest) * chance()));
    }
    const float soft = drift.part * drift.part * (3.0F - 2.0F * drift.part);
    return drift.from + (drift.to - drift.from) * soft;
}

// Each octave is as strong as the others.
float Synth::pink()
{
    const float white = noise();
    _pink[0]          = 0.99765F * _pink[0] + white * 0.0990460F;
    _pink[1]          = 0.96300F * _pink[1] + white * 0.2965164F;
    _pink[2]          = 0.57000F * _pink[2] + white * 1.0526913F;
    return (_pink[0] + _pink[1] + _pink[2] + white * 0.1848F) * 0.16F;
}

// Deeper.
float Synth::brown()
{
    _brown = (_brown + 0.045F * noise()) / 1.03F;
    return _brown * 2.2F;
}

float Synth::tone(float frequency)
{
    const float step     = frequency / _rate;
    const float position = static_cast<float>(_phase) / 4294967296.0F;
    _phase += static_cast<std::uint32_t>(step * 4294967296.0F);
    // About as loud as each other.
    Shape shape = _sound == Sound::Ultrasound ? Shape::Sine : _shape.load();
    // Too high for the other parts of these waves: only the main one is left.
    if (step > 1.0F / 6.0F) {
        shape = Shape::Sine;
    }
    switch (shape) {
        case Shape::Triangle:
            return 0.8F * (position < 0.5F ? 4.0F * position - 1.0F : 3.0F - 4.0F * position);
        case Shape::Square: {
            const float half = position < 0.5F ? position + 0.5F : position - 0.5F;
            return 0.32F * ((position < 0.5F ? 1.0F : -1.0F) + edge(position, step) - edge(half, step));
        }
        case Shape::Saw:
            return 0.42F * (2.0F * position - 1.0F - edge(position, step));
        default:
            return 0.7F * std::sin(2.0F * Pi * position);
    }
}

float Synth::sweep()
{
    _sweep_part += 1.0F / (_rate * SweepSeconds);
    if (_sweep_part >= 1.0F) {
        _sweep_part = 0.0F;
    }
    if (_sweep_part == 0.0F || _smooth < SweepFrom) {
        _smooth = SweepFrom;
    }
    _smooth *= 1.0F + std::log(SweepTo / SweepFrom) / (_rate * SweepSeconds);
    // Silent where it starts again.
    const float ends     = std::min(1.0F, std::min(_sweep_part, 1.0F - _sweep_part) * 60.0F);
    const float position = static_cast<float>(_phase) / 4294967296.0F;
    _phase += static_cast<std::uint32_t>(_smooth / _rate * 4294967296.0F);
    return 0.7F * ends * std::sin(2.0F * Pi * position);
}

float Synth::rain()
{
    // The far drops are a soft hiss, the near ones can be told apart.
    const float hiss = pink();
    _low[0] += (hiss - _low[0]) * 0.12F;
    const float far = (hiss - _low[0] * 0.75F) * (0.75F + 0.35F * drift(_drifts[0], 2.0F, 6.0F));
    if (chance() < 26.0F / _rate) {
        auto& drop      = _drops[_next_drop];
        _next_drop      = (_next_drop + 1) % _drops.size();
        const float big = chance();
        drop.phase      = 0.0F;
        drop.step       = 2.0F * Pi * (4200.0F - 2700.0F * big + 500.0F * noise()) / _rate;
        drop.level      = 0.05F + 0.26F * big * big;
        drop.decay      = std::exp(-1.0F / (_rate * (0.004F + 0.012F * big)));
    }
    float near = 0.0F;
    for (auto& drop : _drops) {
        if (drop.level > 0.001F) {
            near += drop.level * std::sin(drop.phase);
            drop.phase += drop.step;
            // It rises a little, as a bubble does.
            drop.step *= 1.00012F;
            drop.level *= drop.decay;
        }
    }
    return far + near;
}

float Synth::waves()
{
    _swell += _swell_speed;
    if (_swell >= 1.0F || _swell_speed <= 0.0F) {
        _swell       = 0.0F;
        _swell_speed = 1.0F / (_rate * (7.0F + 5.0F * chance()));
    }
    // It comes quickly and leaves slowly.
    const float rise     = 0.38F;
    const float part     = _swell < rise ? _swell / rise : (1.0F - _swell) / (1.0F - rise);
    const float strength = part * part * (3.0F - 2.0F * part);
    const float opening  = 0.035F + 0.30F * strength;
    const float white    = noise();
    _low[0] += (white - _low[0]) * opening;
    _low[1] += (_low[0] - _low[1]) * std::min(1.0F, opening * 2.2F);
    // The one before is still going away.
    return _low[1] * (0.22F + 1.0F * strength) + brown() * 0.16F;
}

float Synth::wind()
{
    const float gust   = drift(_drifts[0], 1.2F, 4.5F);
    const float center = 240.0F + 620.0F * (0.65F * gust + 0.35F * drift(_drifts[1], 0.4F, 1.5F));
    const float speed  = 2.0F * Pi * center / _rate;
    const float input  = pink();
    // Two narrow filters: one whistles higher than the other.
    float result = 0.0F;
    for (std::size_t filter = 0; filter < 2; ++filter) {
        auto& low        = _band[filter * 2];
        auto& band       = _band[filter * 2 + 1];
        const float turn = speed * (filter == 0 ? 1.0F : 1.9F);
        low += turn * band;
        band += turn * (input - low - 0.32F * band);
        result += band * (filter == 0 ? 0.75F : 0.32F);
    }
    return 1.35F * result * (0.30F + 0.95F * gust * gust) + brown() * 0.12F;
}

float Synth::fire()
{
    const float breath = 0.55F + 0.45F * drift(_drifts[0], 0.3F, 1.4F);
    if (chance() < (6.0F + 12.0F * drift(_drifts[1], 0.5F, 3.0F)) / _rate) {
        auto& crack      = _drops[_next_drop];
        _next_drop       = (_next_drop + 1) % _drops.size();
        const float loud = chance();
        crack.level      = 0.05F + 0.6F * loud * loud * loud;
        crack.decay      = std::exp(-1.0F / (_rate * (0.0012F + 0.006F * chance())));
        crack.step       = 0.25F + 0.6F * chance();
    }
    float cracks = 0.0F;
    for (auto& crack : _drops) {
        if (crack.level > 0.001F) {
            // A short noise, brighter or darker. Here the phase remembers the filter.
            crack.phase += (noise() - crack.phase) * crack.step;
            cracks += crack.level * crack.phase;
            crack.level *= crack.decay;
        }
    }
    const float hiss = pink();
    _low[0] += (hiss - _low[0]) * 0.25F;
    return brown() * 0.62F * breath + _low[0] * 0.32F * breath + cracks;
}

float Synth::sample(Sound sound)
{
    switch (sound) {
        case Sound::Sweep:
            return sweep();
        case Sound::White:
            return noise() * 0.42F;
        case Sound::Pink:
            return pink();
        case Sound::Brown:
            return brown();
        case Sound::Rain:
            return rain();
        case Sound::Waves:
            return waves();
        case Sound::Wind:
            return wind();
        case Sound::Fire:
            return fire();
        default:
            _smooth += (_frequency - _smooth) / (_rate * SlideSeconds);
            return tone(_smooth);
    }
}

void Synth::forget()
{
    _phase      = 0;
    _smooth     = _sound == Sound::Sweep ? SweepFrom : _frequency.load();
    _sweep_part = 0.0F;
    _brown      = 0.0F;
    // In the middle of a wave, not in its silence.
    _swell       = 0.2F;
    _swell_speed = 1.0F / (_rate * 9.0F);
    _pink.fill(0.0F);
    _low.fill(0.0F);
    _band.fill(0.0F);
    _drifts.fill({});
    _drops.fill({});
}

void Synth::render(std::int16_t* output, std::size_t count)
{
    if (const std::uint32_t asked = _asked.exchange(0); asked != 0) {
        _samples_left = (asked - 1U) * static_cast<std::uint32_t>(_rate);
        _endless      = asked == 1U;
    }
    float peak = 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        const Sound chosen = _sound;
        float target       = _wanted && chosen == _current ? _level.load() : 0.0F;
        if (_wanted && !_endless) {
            const std::uint32_t left = _samples_left;
            if (left == 0) {
                _wanted = false;
                target  = 0.0F;
            } else {
                _samples_left = left - 1;
                target *= std::min(1.0F, static_cast<float>(left) / (_rate * FadeSeconds));
            }
        }
        _gain += (target - _gain) / (_rate * GainSeconds);
        if (target == 0.0F && _gain < Silence) {
            _gain = 0.0F;
            // The new sound starts from the silence.
            if (chosen != _current || !_fresh) {
                _current = chosen;
                _fresh   = true;
                forget();
            }
            output[index] = 0;
            continue;
        }
        _fresh            = false;
        const float value = std::clamp(sample(_current) * _gain, -1.0F, 1.0F);
        output[index]     = static_cast<std::int16_t>(std::lround(value * 32000.0F));
        peak              = std::max(peak, std::abs(value));
    }
    if (peak > _peak) {
        _peak = peak;
    }
    _audible         = _gain > 0.0F;
    _shown_frequency = _smooth;
}

int nearestNote(float frequency)
{
    return std::clamp(static_cast<int>(std::lround(69.0F + 12.0F * std::log2(std::max(frequency, 1.0F) / 440.0F))), 0,
                      127);
}

float noteFrequency(int note)
{
    return 440.0F * std::pow(2.0F, static_cast<float>(note - 69) / 12.0F);
}

float stepped(float frequency, Step step, int change, const Range& range)
{
    if (step == Step::Notes) {
        const float next = noteFrequency(nearestNote(frequency) + change);
        return next < range.lowest || next > range.highest ? frequency : next;
    }
    const float hertz = step == Step::One ? 1.0F : (step == Step::Ten ? 10.0F : 100.0F);
    // On whole numbers, and on the multiples of the step.
    const float place = change > 0 ? std::floor(frequency / hertz + 0.001F) : std::ceil(frequency / hertz - 0.001F);
    return std::clamp((place + static_cast<float>(change)) * hertz, range.lowest, range.highest);
}

}  // namespace sound_maker
