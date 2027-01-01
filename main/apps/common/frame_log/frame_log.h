/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// How fast the games are on the device, for Check-up. Only from the main loop.
namespace frame_log {

// What the time of a picture goes to.
enum class Part : std::uint8_t {
    Moves,
    Drawing,
    Display,
    Light,
    Power,
    Clock,
    Sensor,
    Radio,
    Count,
};

inline const char* nameOf(Part part)
{
    constexpr std::array<const char*, static_cast<std::size_t>(Part::Count)> Names = {
        "moves", "drawing", "sending", "light", "power chip", "clock", "sensor", "radio",
    };
    return Names[static_cast<std::size_t>(part)];
}

struct Game {
    std::string name;
    int framesPerSecond = 0;
    int slowestMs       = 0;
    // Of a picture, on average.
    int drawingMs = 0;
    int displayMs = 0;
    int wholeMs   = 0;
    // What took longest in the slowest one.
    Part blame  = Part::Moves;
    int blameMs = 0;
};

inline constexpr std::size_t MaximumGames = 5;

// The last games played since the start, the newest first.
inline std::vector<Game>& games()
{
    static std::vector<Game> list;
    return list;
}

class Meter {
public:
    using Microseconds = std::uint64_t;

    // A game opens.
    void reset()
    {
        *this = Meter();
    }
    // The loop starts again: what follows belongs to the next picture.
    void turn(Microseconds now)
    {
        close(now);
        _done = _open;
        _open.fill(0);
    }
    // The time from now on goes to this part, until it is changed again. The one of before.
    Part change(Part part, Microseconds now)
    {
        close(now);
        return std::exchange(_part, part);
    }
    // The picture before the last turn lasted this long, during a game.
    void count(std::uint32_t milliseconds)
    {
        ++_pictures;
        _milliseconds += milliseconds;
        for (std::size_t index = 0; index < _done.size(); ++index) {
            _all[index] += _done[index];
        }
        if (milliseconds > _slowest) {
            _slowest          = milliseconds;
            const auto* worst = std::max_element(_done.begin(), _done.end());
            _blame            = static_cast<Part>(worst - _done.begin());
            _blame_time       = *worst;
        }
    }
    bool empty() const
    {
        return _milliseconds == 0;
    }
    int framesPerSecond() const
    {
        return empty() ? 0 : static_cast<int>(static_cast<std::uint64_t>(_pictures) * 1000U / _milliseconds);
    }
    // For Check-up. Too short a game tells nothing.
    void save(const char* name) const
    {
        if (_milliseconds < 3000) {
            return;
        }
        const auto average = [this](Part part) {
            return static_cast<int>((_all[static_cast<std::size_t>(part)] / _pictures + 500) / 1000);
        };
        auto& list = games();
        list.erase(std::remove_if(list.begin(), list.end(), [name](const Game& game) { return game.name == name; }),
                   list.end());
        list.insert(list.begin(),
                    {name, framesPerSecond(), static_cast<int>(_slowest), average(Part::Drawing),
                     average(Part::Display), static_cast<int>((_milliseconds + _pictures / 2) / _pictures), _blame,
                     static_cast<int>((_blame_time + 500) / 1000)});
        if (list.size() > MaximumGames) {
            list.pop_back();
        }
    }

private:
    using Times = std::array<Microseconds, static_cast<std::size_t>(Part::Count)>;

    void close(Microseconds now)
    {
        if (_since != 0) {
            _open[static_cast<std::size_t>(_part)] += now - _since;
        }
        _since = now;
    }

    Part _part                  = Part::Moves;
    Microseconds _since         = 0;
    Times _open                 = {};
    Times _done                 = {};
    Times _all                  = {};
    std::uint32_t _pictures     = 0;
    std::uint32_t _milliseconds = 0;
    std::uint32_t _slowest      = 0;
    Part _blame                 = Part::Moves;
    Microseconds _blame_time    = 0;
};

inline Meter& meter()
{
    static Meter shared;
    return shared;
}

inline Meter::Microseconds clockNow()
{
    return static_cast<Meter::Microseconds>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

// The time until it goes away belongs to this part. One inside another takes its own.
class Timed {
public:
    explicit Timed(Part part) : _before(meter().change(part, clockNow()))
    {
    }
    ~Timed()
    {
        meter().change(_before, clockNow());
    }
    Timed(const Timed&)            = delete;
    Timed& operator=(const Timed&) = delete;

private:
    Part _before;
};

}  // namespace frame_log
