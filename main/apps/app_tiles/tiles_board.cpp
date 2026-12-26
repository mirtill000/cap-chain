/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "tiles_board.h"

#include <algorithm>

namespace {

// 131072, the highest tile that can be made.
constexpr int HighestPower  = 17;
constexpr int HighestDigits = 7;

}  // namespace

namespace tiles {

bool canMove(const Board& board)
{
    for (int y = 0; y < Size; ++y) {
        for (int x = 0; x < Size; ++x) {
            if (board[y][x] == 0 || (x + 1 < Size && board[y][x] == board[y][x + 1]) ||
                (y + 1 < Size && board[y][x] == board[y + 1][x])) {
                return true;
            }
        }
    }
    return false;
}

std::string saveBoard(const Board& board, int score)
{
    std::string text = std::to_string(score) + " ";
    for (const auto& line : board) {
        for (const auto power : line) {
            text += static_cast<char>('a' + power);
        }
    }
    return text;
}

bool loadBoard(std::string_view text, Board& board, int& score)
{
    const auto space = text.find(' ');
    if (space == 0 || space == std::string_view::npos || space > HighestDigits ||
        text.size() != space + 1 + static_cast<std::size_t>(Size) * Size) {
        return false;
    }
    int points = 0;
    for (const char digit : text.substr(0, space)) {
        if (digit < '0' || digit > '9') {
            return false;
        }
        points = points * 10 + (digit - '0');
    }

    Board loaded{};
    int tiles = 0;
    for (int index = 0; index < Size * Size; ++index) {
        const int power = text[space + 1 + static_cast<std::size_t>(index)] - 'a';
        if (power < 0 || power > HighestPower) {
            return false;
        }
        loaded[index / Size][index % Size] = static_cast<std::uint8_t>(power);
        tiles += power > 0 ? 1 : 0;
    }
    // A game always has at least two tiles. Joined tiles give multiples of four.
    if (tiles < 2 || points % 4 != 0 || !canMove(loaded)) {
        return false;
    }
    board = loaded;
    score = points;
    return true;
}

}  // namespace tiles
