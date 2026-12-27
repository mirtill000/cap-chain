/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "beat_rules.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace {

constexpr int BeatsPerBar  = 4;
constexpr int BarsPerPart  = 8;
constexpr int MissDamage   = 8;
constexpr int WrongDamage  = 4;
constexpr float EndSeconds = 1.5F;
constexpr float SkillShare = 0.7F;

struct Part {
    float beatsPerMinute;
    // How often there is a note on the beat, and between two beats.
    float onBeat;
    float between;
};

constexpr std::array<Part, beat_tap::Bars / BarsPerPart> Parts = {{
    {96.0F, 0.75F, 0.0F},
    {104.0F, 0.9F, 0.18F},
    {112.0F, 0.95F, 0.35F},
    {120.0F, 1.0F, 0.5F},
}};

struct Chord {
    std::uint8_t bass;
    std::array<std::uint8_t, 6> notes;
};

// Four songs of four chords.
constexpr Chord C                                   = {36, {60, 64, 67, 72, 76, 79}};
constexpr Chord G                                   = {43, {59, 62, 67, 71, 74, 79}};
constexpr Chord Am                                  = {45, {60, 64, 69, 72, 76, 81}};
constexpr Chord F                                   = {41, {60, 65, 69, 72, 77, 81}};
constexpr Chord Em                                  = {40, {59, 64, 67, 71, 76, 79}};
constexpr Chord Dm                                  = {38, {62, 65, 69, 74, 77, 81}};
constexpr std::array<std::array<Chord, 4>, 4> Songs = {{
    {{C, G, Am, F}},
    {{Am, F, C, G}},
    {{C, Am, Dm, G}},
    {{F, G, Em, Am}},
}};

}  // namespace

namespace beat_tap {

void Rules::start(std::uint32_t seed)
{
    _random = motion_game::Random(seed);
    _time   = 0.0F;
    _beat   = 0;
    _next   = 0;
    _points = 0;
    _combo  = 0;
    _best   = 0;
    _life   = FullLife;
    _over   = false;
    compose();
}

void Rules::compose()
{
    _notes.clear();
    _beats.clear();
    const auto& song = Songs[std::min<std::size_t>(static_cast<std::size_t>(_random.part() * 4.0F), 3)];
    float time       = LeadSeconds;
    int step         = 2;
    int last_lane    = 1;
    int same         = 0;
    for (int bar = 0; bar < Bars; ++bar) {
        const auto& part     = Parts[static_cast<std::size_t>(bar / BarsPerPart)];
        const auto& chord    = song[static_cast<std::size_t>(bar % 4)];
        const float interval = 60.0F / part.beatsPerMinute;
        for (int beat = 0; beat < BeatsPerBar; ++beat) {
            _beats.push_back({time, static_cast<std::uint8_t>(beat), chord.bass});
            for (int half = 0; half < 2; ++half) {
                const bool first = beat == 0 && half == 0;
                if (!first && _random.part() >= (half == 0 ? part.onBeat : part.between)) {
                    continue;
                }
                // The melody walks along the chord, and the buttons follow it.
                step += static_cast<int>(std::floor(_random.between(-2.0F, 3.0F)));
                step     = step < 0 ? -step : (step > 5 ? 10 - step : step);
                step     = std::clamp(step, 0, 5);
                int lane = step / 2;
                same     = lane == last_lane ? same + 1 : 0;
                if (same >= 3) {
                    lane = (lane + 1) % Lanes;
                    step = lane * 2;
                    same = 0;
                }
                last_lane = lane;
                _notes.push_back({time + static_cast<float>(half) * interval * 0.5F,
                                  chord.notes[static_cast<std::size_t>(step)], static_cast<std::uint8_t>(lane),
                                  Mark::Waiting});
            }
            time += interval;
        }
    }
    _end = _notes.back().time + EndSeconds;
}

void Rules::hurt(int amount)
{
    _combo = 0;
    _life  = std::max(0, _life - amount);
    _over  = _over || _life == 0;
}

std::uint8_t Rules::step(float seconds)
{
    if (_over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _time += seconds;
    if (_beat < _beats.size() && _time >= _beats[_beat].time) {
        ++_beat;
        events |= OnBeat;
    }
    while (_next < _notes.size() && _notes[_next].time + GoodSeconds < _time) {
        auto& note = _notes[_next++];
        if (note.mark == Mark::Waiting) {
            note.mark = Mark::Missed;
            events |= Lost;
            hurt(MissDamage);
        }
    }
    _over = _over || _time >= _end;
    return events;
}

const Note* Rules::press(int lane)
{
    if (_over) {
        return nullptr;
    }
    for (auto index = _next; index < _notes.size() && _notes[index].time <= _time + GoodSeconds; ++index) {
        auto& note = _notes[index];
        if (note.mark != Mark::Waiting || note.lane != lane) {
            continue;
        }
        const bool perfect = std::abs(note.time - _time) <= PerfectSeconds;
        note.mark          = perfect ? Mark::Perfect : Mark::Good;
        _points += perfect ? 2 : 1;
        _best = std::max(_best, ++_combo);
        _life = std::min(FullLife, _life + (perfect ? 3 : 1));
        return &note;
    }
    hurt(WrongDamage);
    return nullptr;
}

int Rules::score() const
{
    if (_notes.empty()) {
        return 0;
    }
    const auto count = static_cast<float>(_notes.size());
    const float play = static_cast<float>(_points) / (2.0F * count);
    const float row  = static_cast<float>(_best) / count;
    return static_cast<int>(
        std::lround(static_cast<float>(BestScore) * (SkillShare * play + (1.0F - SkillShare) * row)));
}

}  // namespace beat_tap
