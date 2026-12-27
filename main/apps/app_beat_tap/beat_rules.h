/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <cstddef>
#include <cstdint>
#include <vector>

// A song made on the spot, and how well it is played. No dependency on the display or on the sound.
namespace beat_tap {

inline constexpr int Lanes            = 3;
inline constexpr int Bars             = 32;
inline constexpr int FullLife         = 100;
inline constexpr int BestScore        = 10000;
inline constexpr float PerfectSeconds = 0.05F;
inline constexpr float GoodSeconds    = 0.12F;
// Before the first note.
inline constexpr float LeadSeconds = 2.4F;

enum class Mark : std::uint8_t {
    Waiting,
    Missed,
    Good,
    Perfect,
};

struct Note {
    float time = 0.0F;
    // For the sound.
    std::uint8_t midi = 60;
    std::uint8_t lane = 0;
    Mark mark         = Mark::Waiting;
};

struct Beat {
    float time = 0.0F;
    // Of the bar, from 0.
    std::uint8_t number = 0;
    // Lowest note of the chord.
    std::uint8_t bass = 36;
};

enum Event : std::uint8_t {
    NoEvent = 0,
    OnBeat  = 1 << 0,
    Lost    = 1 << 1,
};

class Rules {
public:
    void start(std::uint32_t seed);
    std::uint8_t step(float seconds);
    // The note that was played, or null when there was none.
    const Note* press(int lane);

    float time() const
    {
        return _time;
    }
    const std::vector<Note>& notes() const
    {
        return _notes;
    }
    const Beat& lastBeat() const
    {
        return _beats[_beat == 0 ? 0 : _beat - 1];
    }
    int combo() const
    {
        return _combo;
    }
    int life() const
    {
        return _life;
    }
    bool over() const
    {
        return _over;
    }
    int score() const;

private:
    void compose();
    void hurt(int amount);

    motion_game::Random _random{1};
    std::vector<Note> _notes;
    std::vector<Beat> _beats;
    float _time       = 0.0F;
    float _end        = 0.0F;
    std::size_t _beat = 0;
    // The first note that can still be played.
    std::size_t _next = 0;
    // Half points, two for a perfect note.
    int _points = 0;
    int _combo  = 0;
    int _best   = 0;
    int _life   = FullLife;
    bool _over  = false;
};

}  // namespace beat_tap
