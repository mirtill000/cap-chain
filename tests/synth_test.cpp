/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_sound_maker/synth.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace sound_maker;

namespace {

constexpr std::uint32_t Rate = 22050;

std::vector<std::int16_t> play(Synth& synth, float seconds)
{
    std::vector<std::int16_t> samples(static_cast<std::size_t>(seconds * static_cast<float>(synth.rate())));
    // In parts, as the audio asks for them.
    for (std::size_t first = 0; first < samples.size(); first += 128) {
        synth.render(samples.data() + first, std::min<std::size_t>(128, samples.size() - first));
    }
    return samples;
}

float loudness(const std::vector<std::int16_t>& samples, std::size_t first, std::size_t count)
{
    double sum = 0.0;
    for (std::size_t index = first; index < first + count; ++index) {
        sum += static_cast<double>(samples[index]) * samples[index];
    }
    return static_cast<float>(std::sqrt(sum / static_cast<double>(count)) / 32000.0);
}

// How strong a frequency is.
float strength(const std::vector<std::int16_t>& samples, std::size_t first, std::size_t count, float frequency,
               double rate = HighRate)
{
    double real      = 0.0;
    double imaginary = 0.0;
    for (std::size_t index = 0; index < count; ++index) {
        const double window =
            0.5 - 0.5 * std::cos(6.283185307 * static_cast<double>(index) / static_cast<double>(count));
        const double angle = 6.283185307 * static_cast<double>(frequency) * static_cast<double>(index) / rate;
        real += window * samples[first + index] * std::cos(angle);
        imaginary += window * samples[first + index] * std::sin(angle);
    }
    return static_cast<float>(std::hypot(real, imaginary) * 4.0 / static_cast<double>(count) / 32000.0);
}

void testTone()
{
    for (const auto shape : {Shape::Sine, Shape::Triangle, Shape::Square, Shape::Saw}) {
        for (const float frequency : {50.0F, 440.0F, 1000.0F, 3456.0F, 10000.0F, 18000.0F, 22000.0F}) {
            Synth synth(HighRate);
            synth.setShape(shape);
            synth.setFrequency(frequency);
            synth.setLevel(1.0F);
            synth.play(0);
            const auto samples = play(synth, 1.5F);
            const float right  = strength(samples, HighRate / 2, HighRate, frequency);
            CHECK(right > 0.25F);
            CHECK(strength(samples, HighRate / 2, HighRate, frequency + 5.0F) < right * 0.1F);
            // What folds back from above the limit stays far below the tone.
            for (const float other : {130.0F, 777.0F, 1550.0F, 2550.0F, 5150.0F, 7300.0F}) {
                if (std::abs(std::remainder(other, frequency)) > 40.0F) {
                    CHECK(strength(samples, HighRate / 2, HighRate, other) < right * 0.13F);
                }
            }
        }
    }
}

void testSweep()
{
    Synth synth(HighRate);
    synth.setSound(Sound::Sweep);
    synth.setLevel(1.0F);
    synth.play(0);
    float highest = 0.0F;
    float before  = 0.0F;
    int restarts  = 0;
    for (int part = 0; part < 250; ++part) {
        const auto samples = play(synth, 0.1F);
        const float now    = synth.currentFrequency();
        CHECK(now >= 99.0F && now <= 18000.0F);
        restarts += now < before ? 1 : 0;
        before  = now;
        highest = std::max(highest, now);
    }
    CHECK(restarts == 2 && highest > 16500.0F);
}

void testClicks()
{
    // Start, change and stop without a jump.
    Synth synth(Rate);
    synth.setFrequency(200.0F);
    synth.setLevel(1.0F);
    std::vector<std::int16_t> all;
    const auto add = [&](float seconds) {
        const auto samples = play(synth, seconds);
        all.insert(all.end(), samples.begin(), samples.end());
    };
    CHECK(!synth.playing());
    add(0.1F);
    CHECK(loudness(all, 0, all.size()) == 0.0F);
    synth.play(0);
    CHECK(synth.playing());
    add(0.5F);
    synth.setFrequency(260.0F);
    add(0.2F);
    synth.setLevel(0.2F);
    add(0.2F);
    synth.stop();
    CHECK(!synth.wanted() && synth.playing());
    add(0.5F);
    CHECK(!synth.playing());
    int largest = 0;
    for (std::size_t index = 1; index < all.size(); ++index) {
        largest = std::max(largest, std::abs(all[index] - all[index - 1]));
    }
    // A sine of 260 Hz moves by 1660 at most.
    CHECK(largest < 1800);
    CHECK(all.back() == 0);
}

void testSounds()
{
    for (int number = 0; number < static_cast<int>(Sound::Count); ++number) {
        const auto sound = static_cast<Sound>(number);
        // One second is the same number of samples only at the usual rate.
        if (needsHighRate(sound)) {
            continue;
        }
        Synth synth(Rate, 5);
        synth.setSound(sound);
        synth.setLevel(1.0F);
        synth.play(0);
        const auto samples = play(synth, 60.0F);
        std::size_t cut    = 0;
        double sum         = 0.0;
        for (const auto sample : samples) {
            cut += std::abs(static_cast<int>(sample)) >= 32000 ? 1 : 0;
            sum += sample;
        }
        const float whole = loudness(samples, Rate, samples.size() - Rate);
        float lowest      = 1.0F;
        float highest     = 0.0F;
        for (std::size_t second = 1; second < 60; ++second) {
            const float now = loudness(samples, second * Rate, Rate);
            lowest          = std::min(lowest, now);
            highest         = std::max(highest, now);
        }
        std::printf("sound %d: loudness %.3f, by the second from %.3f to %.3f, cut %zu, middle %.4f\n", number,
                    static_cast<double>(whole), static_cast<double>(lowest), static_cast<double>(highest), cut,
                    sum / static_cast<double>(samples.size()) / 32000.0);
        CHECK(whole > 0.07F && whole < 0.55F);
        CHECK(cut < samples.size() / 5000);
        CHECK(std::abs(sum / static_cast<double>(samples.size())) < 320.0);
        // Never silent for a second, and never the same for the sounds of nature that come and go.
        CHECK(lowest > 0.008F);
        if (sound == Sound::Waves || sound == Sound::Wind) {
            CHECK(highest > lowest * 2.0F);
        }
    }
}

void testTimer()
{
    Synth synth(Rate);
    synth.setSound(Sound::White);
    synth.setLevel(1.0F);
    synth.play(30);
    CHECK(synth.secondsLeft() == 30);
    auto samples = play(synth, 5.0F);
    CHECK(synth.secondsLeft() == 25);
    const float before = loudness(samples, Rate, Rate);
    samples            = play(synth, 20.0F);
    // Softer in the last twenty seconds.
    CHECK(loudness(samples, 19 * Rate, Rate) < before * 0.35F);
    CHECK(synth.playing());
    // Asked again: from the beginning.
    synth.play(10);
    play(synth, 9.0F);
    CHECK(synth.playing() && synth.secondsLeft() == 1);
    samples = play(synth, 2.0F);
    CHECK(!synth.playing() && !synth.wanted() && samples.back() == 0);
    // Without an end, after one with.
    synth.play(0);
    play(synth, 60.0F);
    CHECK(synth.playing() && synth.secondsLeft() == 0);
}

void testSteps()
{
    CHECK(nearestNote(440.0F) == 69 && std::abs(noteFrequency(60) - 261.626F) < 0.01F);
    CHECK(std::abs(stepped(440.0F, Step::Notes, 1, ToneRange) - 466.164F) < 0.01F);
    CHECK(std::abs(stepped(450.0F, Step::Notes, -1, ToneRange) - 415.305F) < 0.01F);
    CHECK(stepped(261.63F, Step::One, 1, ToneRange) == 262.0F && stepped(261.63F, Step::One, -1, ToneRange) == 261.0F);
    CHECK(stepped(440.0F, Step::Hundred, 1, ToneRange) == 500.0F &&
          stepped(440.0F, Step::Hundred, -1, ToneRange) == 400.0F);
    for (const auto step : {Step::Notes, Step::One, Step::Ten, Step::Hundred}) {
        for (const int change : {1, -1, 5, -5}) {
            float frequency = 440.0F;
            for (int count = 0; count < 20000; ++count) {
                frequency = stepped(frequency, step, change, ToneRange);
                CHECK(frequency >= ToneRange.lowest && frequency <= ToneRange.highest);
            }
            CHECK(change > 0 ? frequency > 13000.0F : frequency < 30.0F);
        }
    }
}

}  // namespace

int main(int count, char** arguments)
{
    if (count > 1) {
        // To listen to them: raw samples, 16 bit, 22050 Hz.
        for (int number = 0; number < static_cast<int>(Sound::Count); ++number) {
            Synth synth(needsHighRate(static_cast<Sound>(number)) ? HighRate : Rate, 5);
            synth.setSound(static_cast<Sound>(number));
            synth.setLevel(1.0F);
            synth.play(0);
            const auto samples = play(synth, 20.0F);
            std::FILE* file = std::fopen((std::string(arguments[1]) + "/sound" + std::to_string(number)).c_str(), "wb");
            if (file != nullptr) {
                std::fwrite(samples.data(), 2, samples.size(), file);
                std::fclose(file);
            }
        }
        return 0;
    }
    testTone();
    testSweep();
    testClicks();
    testSounds();
    testTimer();
    testSteps();
    return finish();
}
