/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The way of a flight, to see it again beside the next ones. No dependency on the display or on the hardware.
namespace flight {

struct TrackPoint {
    // Metres, or what the game counts with.
    float x      = 0.0F;
    float y      = 0.0F;
    float height = 0.0F;
    // Degrees: where it goes, or how much the nose is up.
    float angle = 0.0F;
    int score   = 0;
};

class Track {
public:
    static constexpr float Every        = 0.2F;
    static constexpr std::size_t Most   = 920;
    static constexpr std::size_t Header = 16;
    static constexpr std::size_t Size   = 10;
    static constexpr std::size_t Bytes  = Header + Most * Size;

    // Takes all the memory that it will need. Places are kept in steps of the unit, up to 32000 of them.
    explicit Track(float unit);

    void start(std::uint32_t seed);
    // At each step of the game.
    void add(const TrackPoint& point, float seconds);
    void finish(int score)
    {
        _score = score;
    }

    bool empty() const
    {
        return _samples.size() < 2;
    }
    std::uint32_t seed() const
    {
        return _seed;
    }
    // At the end of the flight.
    int score() const
    {
        return _score;
    }
    float seconds() const;
    // After so many seconds. Empty after the end.
    std::optional<TrackPoint> at(float seconds) const;
    TrackPoint last() const;
    void swap(Track& other);

    std::string save() const;
    // False, with nothing in it, when this is not a track.
    bool load(const std::string& bytes);

private:
    struct Sample {
        std::int16_t x      = 0;
        std::int16_t y      = 0;
        std::int16_t height = 0;
        std::int16_t angle  = 0;
        std::int16_t score  = 0;
    };

    std::int16_t packed(float value, float unit) const;
    TrackPoint pointOf(const Sample& sample) const;

    float _unit;
    std::uint32_t _seed = 0;
    int _score          = 0;
    // Until the next sample.
    float _wait = 0.0F;
    std::vector<Sample> _samples;
};

}  // namespace flight
