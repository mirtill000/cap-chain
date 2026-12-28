/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "turn_rules.h"

#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

// The pictures of Your Turn, on the canvas of the device.
namespace your_turn {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xFFE2B0,
    .surface    = 0xFFF9EE,
    .text       = 0x7A4A12,
    .secondary  = 0xA2743A,
    .accent     = 0xEE9C46,
    .track      = 0xF6CD94,
};

struct Field {
    const char* title;
    std::string value;
};

void drawSetup(const char* title, const std::vector<Field>& fields, std::size_t selected, bool last);

// Both sides, ready to be turned. The memory is taken only while the coin is used.
class Coin {
public:
    Coin();
    ~Coin();

    // The turn goes from 0, heads, by half turns: an odd number is tails.
    void draw(float half_turns, float height, const char* label, const std::string& hint) const;

private:
    std::unique_ptr<lgfx::LGFX_Sprite> _heads;
    std::unique_ptr<lgfx::LGFX_Sprite> _tails;
};

// The one under the light is larger. Once it has stopped the others fade.
void drawPlayers(int players, int lit, bool stopped);

// Up to this number of players are shown.
void drawTeams(const std::vector<std::vector<int>>& teams, int shown);

void drawClock(const TurnClock& clock);
void drawTotals(const TurnClock& clock);

}  // namespace your_turn
