/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace tiles {

inline constexpr int Size = 4;

// Powers of two, 0 for an empty cell.
using Board = std::array<std::array<std::uint8_t, Size>, Size>;

bool canMove(const Board& board);

// The score, then a letter for each cell: 'a' is empty, 'b' is 2, 'c' is 4.
std::string saveBoard(const Board& board, int score);
// False, with nothing changed, for a damaged text or a board without moves.
bool loadBoard(std::string_view text, Board& board, int& score);

}  // namespace tiles
