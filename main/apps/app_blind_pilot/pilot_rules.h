/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// A submarine among the mines: one steers it without seeing them, the other one has the chart and talks. The sea comes
// from the same seed on both. Only the pilot moves the submarine and decides what happens; the one with the chart is
// told. Places are from the center of the sea, y down, the same on both. No dependency on the hardware.
namespace blind_pilot {

inline constexpr float SeaRadius    = 130.0F;
inline constexpr float SubRadius    = 7.0F;
inline constexpr float MineRadius   = 7.0F;
inline constexpr float ChestRadius  = 9.0F;
inline constexpr float PortRadius   = 15.0F;
inline constexpr float RoundSeconds = 90.0F;
inline constexpr float FlareSeconds = 1.5F;
// How far around the submarine a flare shows the mines.
inline constexpr float FlareReach = 75.0F;
// From here the hull hears a mine.
inline constexpr float AlarmReach = 30.0F;
inline constexpr int Chests       = 3;
inline constexpr int HullPlates   = 3;
inline constexpr int Flares       = 2;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

struct Mine {
    Vector anchor;
    // From level 1 some go back and forth, always as far.
    Vector swing;
    float phase = 0.0F;
};

enum Event : std::uint8_t {
    Exploded = 1U << 0U,
    Taken    = 1U << 1U,
    // The port is open: all the chests are on board.
    Opened  = 1U << 2U,
    Arrived = 1U << 3U,
    Sunk    = 1U << 4U,
    TimeUp  = 1U << 5U,
    Flared  = 1U << 6U,
    Edge    = 1U << 7U,
};

using Bytes = std::vector<std::uint8_t>;

class Rules {
public:
    // Level 0 is the first one.
    void start(std::uint32_t seed, int level, bool pilot);
    // The tilt goes from -1 to 1 and counts only for the pilot.
    std::uint8_t step(Vector tilt, float seconds);
    // The one with the chart lights up the sea for the pilot, a few times.
    std::uint8_t flare();

    // For the other device. What must arrive, once and in order.
    std::optional<Bytes> takeNews();
    // The last one counts. Empty for the one with the chart.
    Bytes state() const;
    std::uint8_t receive(const Bytes& news);
    void receiveState(const Bytes& state);

    const std::vector<Mine>& mines() const
    {
        return _mines;
    }
    Vector placeOf(const Mine& mine) const;
    bool exploded(std::size_t mine) const
    {
        return (_gone & 1U << mine) != 0;
    }
    const std::vector<Vector>& chests() const
    {
        return _chests;
    }
    bool taken(std::size_t chest) const
    {
        return (_taken & 1U << chest) != 0;
    }
    int chestsTaken() const;
    bool open() const
    {
        return chestsTaken() == Chests;
    }
    const Vector& port() const
    {
        return _port;
    }
    const Vector& place() const
    {
        return _place;
    }
    const Vector& speed() const
    {
        return _speed;
    }
    // The hull still whole, from 3 to 0.
    int hull() const
    {
        return _hull;
    }
    int flares() const
    {
        return _flares;
    }
    float flareLeft() const
    {
        return _flare_left;
    }
    // From 0, far from the mines, to 1. It does not tell on which side.
    float danger() const;
    // An explosion throws the submarine away, and for a moment it cannot be steered or hit.
    bool stunned() const
    {
        return _stunned > 0.0F;
    }
    float secondsLeft() const
    {
        return _left;
    }
    bool pilot() const
    {
        return _pilot;
    }
    bool over() const
    {
        return _over;
    }
    bool arrived() const
    {
        return _arrived;
    }

private:
    std::uint8_t end(bool arrived, std::uint8_t why);
    void tell(std::uint8_t events);

    std::vector<Mine> _mines;
    std::vector<Vector> _chests;
    Vector _port;
    Vector _place;
    Vector _speed;
    std::optional<Bytes> _news;
    std::uint32_t _gone = 0;
    std::uint8_t _taken = 0;
    int _hull           = HullPlates;
    int _flares         = Flares;
    float _flare_left   = 0.0F;
    float _stunned      = 0.0F;
    float _left         = RoundSeconds;
    bool _edge          = false;
    bool _pilot         = true;
    bool _over          = true;
    bool _arrived       = false;
};

}  // namespace blind_pilot
