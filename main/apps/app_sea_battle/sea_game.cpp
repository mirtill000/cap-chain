/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sea_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::write;

namespace {

constexpr int Middle        = 120;
constexpr int CellSize      = 25;
constexpr int SeaSize       = CellSize * sea_battle::Side;
constexpr int SeaX          = (240 - SeaSize) / 2;
constexpr int SeaY          = 36;
constexpr float LookSeconds = 1.3F;
constexpr float LastSeconds = 2.4F;

constexpr std::uint32_t Water  = 0x9FD3E8;
constexpr std::uint32_t Deep   = 0x86C3DD;
constexpr std::uint32_t Foam   = 0xE6F6FC;
constexpr std::uint32_t Hull   = 0x6B7FA6;
constexpr std::uint32_t Deck   = 0xF3EBD9;
constexpr std::uint32_t Flame  = 0xF07F5E;
constexpr std::uint32_t Wreck  = 0x8A93A8;
constexpr std::uint32_t Cursor = 0xFFC24A;
constexpr std::uint32_t White  = 0xFFFFFF;

// The kinds of messages.
constexpr std::uint8_t FleetReady = 1;
constexpr std::uint8_t ShotAt     = 2;
constexpr std::uint8_t AnswerTo   = 3;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

int centerX(int cell)
{
    return SeaX + cell % sea_battle::Side * CellSize + CellSize / 2;
}

int centerY(int cell)
{
    return SeaY + cell / sea_battle::Side * CellSize + CellSize / 2;
}

}  // namespace

namespace sea_battle {

void SeaGame::start(const duo::Round& round, std::uint32_t)
{
    *this  = SeaGame{};
    _first = round.first();
    _rules.deal(GetHAL().randomU32());
}

void SeaGame::begin()
{
    if (_stage == Stage::Placed && _peer_placed) {
        _stage = Stage::Fighting;
        _rules.begin(_first);
        _news.clear();
    }
}

void SeaGame::step(const duo::Controls& controls, duo::Line& line)
{
    _time += duo::StepSeconds;
    _show_for = std::max(0.0F, _show_for - duo::StepSeconds);
    if (_stage == Stage::Placing) {
        place(controls, line);
    } else if (_stage == Stage::Fighting && _show_for <= 0.0F && _rules.myTurn()) {
        aim(controls, line);
    }
}

void SeaGame::place(const duo::Controls& controls, duo::Line& line)
{
    if (controls.previous || controls.next) {
        _rules.deal(GetHAL().randomU32());
        audio::play_effect({EffectShape::Noise, 500.0F, 900.0F, 0.18F, 0.2F, 0.0F});
    } else if (controls.ok) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _stage = Stage::Placed;
        line.send({FleetReady});
        begin();
    }
}

// Those that are already known are skipped.
void SeaGame::moveCursor(int change)
{
    int& place = _choosing_row ? _row : _column;
    for (int count = 0; count < Side; ++count) {
        place = (place + change + Side) % Side;
        if (!_choosing_row || _rules.theirs()[static_cast<std::size_t>(_row * Side + _column)] == Mark::Unknown) {
            break;
        }
    }
    audio::play_ui_sfx(audio::UiSfx::Navigate);
}

void SeaGame::aim(const duo::Controls& controls, duo::Line& line)
{
    if (controls.previous || controls.next) {
        moveCursor(controls.next ? 1 : -1);
    } else if (controls.ok && !_choosing_row) {
        _choosing_row = true;
        if (_rules.theirs()[static_cast<std::size_t>(_row * Side + _column)] != Mark::Unknown) {
            moveCursor(1);
        }
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    } else if (controls.ok) {
        const int cell = _row * Side + _column;
        _choosing_row  = false;
        if (_rules.shoot(cell)) {
            line.send({ShotAt, static_cast<std::uint8_t>(cell)});
            audio::play_effect({EffectShape::Noise, 1400.0F, 260.0F, 0.3F, 0.4F, 0.0F});
        } else {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
    }
}

void SeaGame::receive(const duo::Message& message, duo::Line& line)
{
    if (message.empty()) {
        return;
    }
    if (message[0] == FleetReady) {
        _peer_placed = true;
        begin();
    } else if (message[0] == ShotAt && message.size() == 2) {
        if (const auto answer = _rules.answer(message[1])) {
            line.send({AnswerTo, static_cast<std::uint8_t>(answer->cell), static_cast<std::uint8_t>(answer->mark),
                       static_cast<std::uint8_t>(answer->ship.cell), static_cast<std::uint8_t>(answer->ship.length),
                       static_cast<std::uint8_t>(answer->ship.down ? 1 : 0)});
            show(*answer, false);
        }
    } else if (message[0] == AnswerTo && message.size() == 6 && message[2] <= static_cast<std::uint8_t>(Mark::Sunk)) {
        Answer answer;
        answer.cell = message[1];
        answer.mark = static_cast<Mark>(message[2]);
        answer.ship = {message[3], message[4], message[5] != 0, message[4]};
        if (_rules.apply(answer)) {
            show(answer, true);
        }
    }
}

void SeaGame::show(const Answer& answer, bool mine)
{
    _shown      = answer;
    _shown_mine = mine;
    _show_for   = _rules.over() ? LastSeconds : LookSeconds;
    switch (answer.mark) {
        case Mark::Sunk:
            _news = "Sunk!";
            audio::play_effect({EffectShape::Noise, 700.0F, 90.0F, 0.7F, 0.45F, 0.1F});
            audio::play_effect(
                {EffectShape::Triangle, mine ? 523.0F : 330.0F, mine ? 1047.0F : 110.0F, 0.4F, 0.3F, 0.2F});
            duo::feel::pulse(1.0F);
            break;
        case Mark::Hit:
            _news = "Hit!";
            audio::play_effect({EffectShape::Noise, 900.0F, 160.0F, 0.35F, 0.4F, 0.1F});
            duo::feel::pulse(0.8F);
            break;
        default:
            _news = "Water";
            audio::play_effect({EffectShape::Sine, 500.0F, 180.0F, 0.2F, 0.3F, 0.1F});
            duo::feel::pulse(0.3F);
            break;
    }
}

/* --------------------------------- Drawing -------------------------------- */

void SeaGame::drawShip(lgfx::LGFX_Sprite& canvas, const Ship& ship, bool sunk) const
{
    const int x      = SeaX + ship.cell % Side * CellSize + 3;
    const int y      = SeaY + ship.cell / Side * CellSize + 3;
    const int length = ship.length * CellSize - 6;
    const int width  = ship.down ? CellSize - 6 : length;
    const int height = ship.down ? length : CellSize - 6;
    gfx::fillSmoothRoundRect(canvas, x, y, width, height, 9, sunk ? Wreck : Hull);
    gfx::fillSmoothRoundRect(canvas, x + 3, y + 3, width - 6, height - 6, 6, sunk ? 0xB7BFCE : Deck);
}

void SeaGame::drawMark(lgfx::LGFX_Sprite& canvas, int cell, Mark mark, bool on_ship) const
{
    const int x = centerX(cell);
    const int y = centerY(cell);
    if (mark == Mark::Miss) {
        gfx::fillSmoothCircle(canvas, x, y, 4, Foam);
    } else if (mark == Mark::Hit || (mark == Mark::Sunk && on_ship)) {
        gfx::fillSmoothCircle(canvas, x, y, 8, Flame);
        gfx::fillSmoothCircle(canvas, x, y + 1, 4, Cursor);
    } else if (mark == Mark::Sunk) {
        gfx::drawWideLine(canvas, x - 5, y - 5, x + 5, y + 5, 1.8F, Flame);
        gfx::drawWideLine(canvas, x + 5, y - 5, x - 5, y + 5, 1.8F, Flame);
    }
}

void SeaGame::drawSea(lgfx::LGFX_Sprite& canvas, bool mine) const
{
    gfx::fillSmoothRoundRect(canvas, SeaX - 5, SeaY - 5, SeaSize + 10, SeaSize + 10, 12, Theme.surface);
    for (int cell = 0; cell < Cells; ++cell) {
        const int x = SeaX + cell % Side * CellSize;
        const int y = SeaY + cell / Side * CellSize;
        canvas.fillRect(x, y, CellSize, CellSize, (cell % Side + cell / Side) % 2 == 0 ? Water : Deep);
    }
    if (mine) {
        for (const auto& ship : _rules.fleet()) {
            drawShip(canvas, ship, ship.sunk());
        }
    } else {
        for (int index = 0; index < _rules.sunkByMe(); ++index) {
            drawShip(canvas, _rules.found()[static_cast<std::size_t>(index)], true);
        }
    }
    const auto& marks = mine ? _rules.mine() : _rules.theirs();
    for (int cell = 0; cell < Cells; ++cell) {
        drawMark(canvas, cell, marks[static_cast<std::size_t>(cell)], false);
    }
    if (_show_for > 0.0F && _shown_mine != mine) {
        // A ring that opens where the last shot fell.
        const float passed = LookSeconds - std::min(LookSeconds, _show_for);
        const int radius   = 6 + static_cast<int>(std::lround(std::min(1.0F, passed * 2.0F) * 12.0F));
        for (int width = 0; width < 3; ++width) {
            canvas.drawCircle(centerX(_shown.cell), centerY(_shown.cell), radius + width,
                              _shown.mark == Mark::Miss ? White : Flame);
        }
    }
}

// The ships that still float, on the two sides.
void SeaGame::drawFleets(lgfx::LGFX_Sprite& canvas) const
{
    for (int index = 0; index < ShipCount; ++index) {
        gfx::fillSmoothCircle(canvas, 70 - index * 15, 229, 5,
                              index < ShipCount - _rules.lostShips() ? Hull : Theme.surface);
        gfx::fillSmoothCircle(canvas, 170 + index * 15, 229, 5,
                              index < ShipCount - _rules.sunkByMe() ? Flame : Theme.surface);
    }
}

void SeaGame::draw(lgfx::LGFX_Sprite& canvas)
{
    canvas.fillScreen(Theme.background);
    // After a shot the sea where it fell.
    const bool looking = _show_for > 0.0F;
    const bool mine = _stage != Stage::Fighting || (looking ? !_shown_mine : !_rules.myTurn() && !_rules.waitingFor());
    drawSea(canvas, mine);

    std::string title;
    if (_stage == Stage::Placing) {
        title = "Your fleet";
    } else if (_stage == Stage::Placed) {
        title = "Waiting for the other";
    } else if (looking) {
        title = _news;
    } else if (_rules.myTurn()) {
        title = _choosing_row ? "Choose the row" : "Your turn: column";
    } else {
        title = _rules.waitingFor() ? "..." : "The other one aims";
    }
    write(canvas, title.c_str(), Middle, 16, SmallFont, Theme.text, Theme.background);
    if (_stage != Stage::Fighting) {
        write(canvas, _stage == Stage::Placing ? "Arrows: another, OK: ready" : "Ready!", Middle, 228, SmallFont,
              Theme.secondary, Theme.background);
        return;
    }
    drawFleets(canvas);
    if (!looking && _rules.myTurn()) {
        const int x = SeaX + _column * CellSize;
        const int y = SeaY + _row * CellSize;
        for (int width = 0; width < 3; ++width) {
            canvas.drawRoundRect(x - width, SeaY - width, CellSize + 2 * width, SeaSize + 2 * width, 5, Cursor);
        }
        if (_choosing_row) {
            const int beat = static_cast<int>(std::lround(1.5F + 1.5F * std::sin(_time * 7.0F)));
            gfx::fillSmoothCircle(canvas, x + CellSize / 2, y + CellSize / 2, 9 + beat, White);
            gfx::fillSmoothCircle(canvas, x + CellSize / 2, y + CellSize / 2, 6 + beat, Flame);
        }
    }
}

void SeaGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int X    = 62;
    constexpr int Y    = 34;
    constexpr int Size = 29;
    const float turn   = std::fmod(seconds, 3.0F);
    for (int cell = 0; cell < 16; ++cell) {
        canvas.fillRect(X + cell % 4 * Size, Y + cell / 4 * Size, Size, Size,
                        (cell % 4 + cell / 4) % 2 == 0 ? Water : Deep);
    }
    gfx::fillSmoothRoundRect(canvas, X + Size + 3, Y + 2 * Size + 4, 2 * Size - 6, Size - 8, 9, Hull);
    gfx::fillSmoothRoundRect(canvas, X + Size + 6, Y + 2 * Size + 7, 2 * Size - 12, Size - 14, 6, Deck);
    const int column = X + 2 * Size;
    for (int width = 0; width < 3; ++width) {
        canvas.drawRoundRect(column - width, Y - width, Size + 2 * width, 4 * Size + 2 * width, 5, Cursor);
    }
    if (turn > 1.0F) {
        const int row = turn < 1.5F ? 1 : 2;
        gfx::fillSmoothCircle(canvas, column + Size / 2, Y + row * Size + Size / 2, turn > 2.0F ? 12 : 9, Flame);
        gfx::fillSmoothCircle(canvas, column + Size / 2, Y + row * Size + Size / 2, turn > 2.0F ? 6 : 4, Cursor);
    }
}

}  // namespace sea_battle
