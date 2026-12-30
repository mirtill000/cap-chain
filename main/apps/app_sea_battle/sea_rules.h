/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// Two fleets on a small sea. Each device knows only its own. No dependency on the hardware.
namespace sea_battle {

inline constexpr int Side                       = 7;
inline constexpr int Cells                      = Side * Side;
inline constexpr std::array<int, 4> ShipLengths = {4, 3, 2, 2};
inline constexpr int ShipCount                  = static_cast<int>(ShipLengths.size());

struct Ship {
    int cell   = 0;
    int length = 0;
    // Down, or to the right.
    bool down = false;
    int hits  = 0;

    int cellAt(int index) const
    {
        return cell + index * (down ? Side : 1);
    }
    bool sunk() const
    {
        return hits >= length;
    }
};

enum class Mark : std::uint8_t {
    Unknown,
    Miss,
    Hit,
    Sunk,
};

// What a shot found. The ship only when it sinks.
struct Answer {
    int cell  = 0;
    Mark mark = Mark::Miss;
    Ship ship;
};

using Marks = std::array<Mark, Cells>;

class Rules {
public:
    // Another fleet for another seed. Two ships never touch, not even at a corner.
    void deal(std::uint32_t seed);
    // The two fleets are ready.
    void begin(bool first);

    bool myTurn() const
    {
        return _my_turn && !_shot && !over();
    }
    // Turns to it, and waits for the answer. False for a cell that is already known.
    bool shoot(int cell);
    // The answer to the shot of this player. False when none was waiting for it.
    bool apply(const Answer& answer);
    // To a shot of the other one. Empty when it was not its turn.
    std::optional<Answer> answer(int cell);

    const std::array<Ship, ShipCount>& fleet() const
    {
        return _fleet;
    }
    // Where the other one shot.
    const Marks& mine() const
    {
        return _mine;
    }
    // What is known of the other sea. Around a ship that sank there is nothing.
    const Marks& theirs() const
    {
        return _theirs;
    }
    const std::array<Ship, ShipCount>& found() const
    {
        return _found;
    }
    int sunkByMe() const
    {
        return _sunk;
    }
    int lostShips() const;
    int shots() const
    {
        return _shots;
    }
    std::optional<int> waitingFor() const
    {
        return _shot;
    }
    bool won() const
    {
        return _sunk == ShipCount;
    }
    bool lost() const
    {
        return lostShips() == ShipCount;
    }
    bool over() const
    {
        return won() || lost();
    }

private:
    std::array<Ship, ShipCount> _fleet{};
    std::array<Ship, ShipCount> _found{};
    Marks _mine{};
    Marks _theirs{};
    std::optional<int> _shot;
    bool _my_turn = false;
    int _sunk     = 0;
    int _shots    = 0;
};

// Whether a ship covers a cell.
bool covers(const Ship& ship, int cell);

}  // namespace sea_battle
