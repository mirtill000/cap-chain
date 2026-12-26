/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_tiles/tiles_board.h>

int main()
{
    using namespace tiles;

    Board board{};
    board[0] = {1, 2, 3, 17};
    board[3] = {0, 0, 0, 1};
    Board loaded{};
    int score = 0;
    CHECK(loadBoard(saveBoard(board, 3932156), loaded, score));
    CHECK(loaded == board);
    CHECK(score == 3932156);

    // Nothing changes with a text that is not a game.
    const char* damaged[] = {
        "",
        " bbaaaaaaaaaaaaaa",
        "4",
        "4 ",
        "4 bbaaaaaaaaaaaaa",
        "4 bbaaaaaaaaaaaaaaa",
        "-4 bbaaaaaaaaaaaaaa",
        "6 bbaaaaaaaaaaaaaa",
        "4 aaaaaaaaaaaaaaaa",
        "4 baaaaaaaaaaaaaaa",
        "4 bzaaaaaaaaaaaaaa",
        "4 b{aaaaaaaaaaaaaa",
        "4 b\xFF"
        "aaaaaaaaaaaaaa",
        "99999999999999999999 bbaaaaaaaaaaaaaa",
        // No moves left.
        "4 bcbccbcbbcbccbcb",
    };
    for (const char* text : damaged) {
        CHECK(!loadBoard(text, loaded, score));
        CHECK(loaded == board && score == 3932156);
    }

    Board full{};
    for (int index = 0; index < Size * Size; ++index) {
        full[index / Size][index % Size] = static_cast<std::uint8_t>(index + 1);
    }
    CHECK(!canMove(full));
    full[3][3] = full[2][3];
    CHECK(canMove(full));
    return finish();
}
