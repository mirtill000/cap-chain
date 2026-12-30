/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sea_rules.h"

#include <algorithm>
#include <apps/common/motion_game/random.h>
#include <cstdlib>

namespace sea_battle {

namespace {

// The cell itself or one of the eight around it.
bool near(int first, int second)
{
    return std::abs(first % Side - second % Side) <= 1 && std::abs(first / Side - second / Side) <= 1;
}

bool fits(const Ship& ship)
{
    const int along = ship.down ? ship.cell / Side : ship.cell % Side;
    return ship.cell >= 0 && ship.cell < Cells && ship.length > 0 && along + ship.length <= Side;
}

bool touches(const Ship& first, const Ship& second)
{
    for (int index = 0; index < first.length; ++index) {
        for (int other = 0; other < second.length; ++other) {
            if (near(first.cellAt(index), second.cellAt(other))) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace

bool covers(const Ship& ship, int cell)
{
    for (int index = 0; index < ship.length; ++index) {
        if (ship.cellAt(index) == cell) {
            return true;
        }
    }
    return false;
}

void Rules::deal(std::uint32_t seed)
{
    *this = Rules{};
    motion_game::Random random(seed);
    int placed = 0;
    int tries  = 0;
    while (placed < ShipCount) {
        Ship ship;
        ship.length    = ShipLengths[static_cast<std::size_t>(placed)];
        ship.cell      = std::min(Cells - 1, static_cast<int>(random.part() * static_cast<float>(Cells)));
        ship.down      = random.part() < 0.5F;
        const auto end = _fleet.begin() + placed;
        if (fits(ship) &&
            std::none_of(_fleet.begin(), end, [&ship](const Ship& other) { return touches(ship, other); })) {
            _fleet[static_cast<std::size_t>(placed++)] = ship;
        } else if (++tries > 200) {
            // The first ones left no room: from the beginning.
            placed = 0;
            tries  = 0;
        }
    }
}

void Rules::begin(bool first)
{
    _my_turn = first;
}

bool Rules::shoot(int cell)
{
    if (!myTurn() || cell < 0 || cell >= Cells || _theirs[static_cast<std::size_t>(cell)] != Mark::Unknown) {
        return false;
    }
    _shot = cell;
    ++_shots;
    return true;
}

bool Rules::apply(const Answer& answer)
{
    if (!_shot || *_shot != answer.cell || answer.mark == Mark::Unknown) {
        return false;
    }
    if (answer.mark == Mark::Sunk) {
        if (!fits(answer.ship) || !covers(answer.ship, answer.cell) || _sunk >= ShipCount) {
            return false;
        }
        for (int cell = 0; cell < Cells; ++cell) {
            for (int index = 0; index < answer.ship.length; ++index) {
                if (near(answer.ship.cellAt(index), cell) && _theirs[static_cast<std::size_t>(cell)] == Mark::Unknown) {
                    _theirs[static_cast<std::size_t>(cell)] = Mark::Miss;
                }
            }
        }
        for (int index = 0; index < answer.ship.length; ++index) {
            _theirs[static_cast<std::size_t>(answer.ship.cellAt(index))] = Mark::Sunk;
        }
        _found[static_cast<std::size_t>(_sunk++)] = answer.ship;
    } else {
        _theirs[static_cast<std::size_t>(answer.cell)] = answer.mark;
    }
    _shot.reset();
    // Who hits shoots again.
    _my_turn = answer.mark != Mark::Miss;
    return true;
}

std::optional<Answer> Rules::answer(int cell)
{
    if (_my_turn || over() || cell < 0 || cell >= Cells) {
        return std::nullopt;
    }
    Answer answer;
    answer.cell = cell;
    auto& mark  = _mine[static_cast<std::size_t>(cell)];
    if (mark != Mark::Unknown) {
        return std::nullopt;
    }
    const auto ship =
        std::find_if(_fleet.begin(), _fleet.end(), [cell](const Ship& other) { return covers(other, cell); });
    if (ship == _fleet.end()) {
        mark     = Mark::Miss;
        _my_turn = true;
        return answer;
    }
    ++ship->hits;
    mark        = Mark::Hit;
    answer.mark = Mark::Hit;
    if (ship->sunk()) {
        answer.mark = Mark::Sunk;
        answer.ship = *ship;
        for (int index = 0; index < ship->length; ++index) {
            _mine[static_cast<std::size_t>(ship->cellAt(index))] = Mark::Sunk;
        }
    }
    return answer;
}

int Rules::lostShips() const
{
    return static_cast<int>(
        std::count_if(_fleet.begin(), _fleet.end(), [](const Ship& ship) { return ship.length > 0 && ship.sunk(); }));
}

}  // namespace sea_battle
