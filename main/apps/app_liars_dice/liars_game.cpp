/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "liars_game.h"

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
using motion_game::drawDot;
using motion_game::write;

namespace {

constexpr int Middle = 120;
// A look at the dice, and no less than a moment.
constexpr float ShownSeconds = 7.0F;
constexpr float LeastShown   = 1.2F;

constexpr int TheirY     = 17;
constexpr int LastY      = 48;
constexpr int FaceY      = 88;
constexpr int FaceEvery  = 41;
constexpr int FaceSize   = 30;
constexpr int CountY     = 131;
constexpr int ButtonY    = 173;
constexpr int ButtonHigh = 34;
constexpr int ButtonWide = 98;
constexpr int MineY      = 221;
constexpr int MineSize   = 29;
constexpr int MineEvery  = 34;
// The points, in two corners.
constexpr int PointX     = 228;
constexpr int PointEvery = 13;

constexpr std::uint32_t White   = 0xFFFFFF;
constexpr std::uint32_t Mine    = 0x5B8FDC;
constexpr std::uint32_t Their   = 0xE0705A;
constexpr std::uint32_t CupDark = 0xB95442;
constexpr std::uint32_t Gold    = 0xF4C14F;
constexpr std::uint32_t Empty   = 0xC3D3AC;
constexpr std::uint32_t Soft    = 0xEBF2DF;
constexpr std::uint32_t Faded   = 0xB4C29F;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_32};

void drawDie(lgfx::LGFX_Sprite& canvas, int x, int y, int size, int face, std::uint32_t body, std::uint32_t pip)
{
    gfx::fillSmoothRoundRect(canvas, x - size / 2, y - size / 2, size, size, std::max(3, size / 4), body);
    const float aside  = static_cast<float>(size) * 0.26F;
    const float radius = static_cast<float>(size) * 0.095F;
    const auto dot     = [&](float across, float down) {
        drawDot(canvas, static_cast<float>(x) + across * aside, static_cast<float>(y) + down * aside, radius, pip);
    };
    if (face % 2 == 1) {
        dot(0.0F, 0.0F);
    }
    if (face >= 2) {
        dot(-1.0F, -1.0F);
        dot(1.0F, 1.0F);
    }
    if (face >= 4) {
        dot(1.0F, -1.0F);
        dot(-1.0F, 1.0F);
    }
    if (face == 6) {
        dot(-1.0F, 0.0F);
        dot(1.0F, 0.0F);
    }
}

// "3 x" and a die, around the middle.
void drawBid(lgfx::LGFX_Sprite& canvas, const char* before, const liars_dice::Bid& bid, int y, std::uint32_t color,
             std::uint32_t background)
{
    const std::string text = std::string(before) + std::to_string(bid.count) + " x";
    canvas.setFont(&HeaderFont);
    const int width = canvas.textWidth(text.c_str());
    const int left  = Middle - (width + 8 + 30) / 2;
    write(canvas, text.c_str(), left, y, HeaderFont, color, background, lgfx::textdatum_t::middle_left);
    drawDie(canvas, left + width + 8 + 15, y, 30, bid.face,
            background == liars_dice::Theme.surface ? liars_dice::Theme.background : White, liars_dice::Theme.text);
}

int placeOf(int index, int count, int every)
{
    return Middle + (2 * index - count + 1) * every / 2;
}

}  // namespace

namespace liars_dice {

void LiarsGame::start(const duo::Round& round, std::uint32_t now)
{
    _rules.start(round.seed, round.host, round.first());
    _shake.wait(now);
    _liar       = false;
    _rolled     = false;
    _since_roll = 0.0F;
    _since      = 0.0F;
    _time       = 0.0F;
    _choice     = _rules.least().value_or(Bid{1, FirstFace});
}

void LiarsGame::roll()
{
    _rolled     = true;
    _since_roll = 0.0F;
    for (int hit = 0; hit < 5; ++hit) {
        const auto at = static_cast<float>(hit) * 0.11F;
        audio::play_effect({EffectShape::Noise, 1900.0F - at * 900.0F, 700.0F, 0.05F, 0.3F, at});
    }
    duo::feel::pulse(0.4F);
}

void LiarsGame::happen(std::uint8_t events)
{
    if (events == 0) {
        return;
    }
    _since = 0.0F;
    if ((events & NewHand) != 0) {
        _rolled = false;
        _shake.wait(GetHAL().millis());
    }
    if ((events & (NewHand | TheyBid)) != 0) {
        const auto least = _rules.least();
        _choice          = least.value_or(_rules.last());
        // Nothing is above it.
        _liar = !least;
    }
    if ((events & TheyBid) != 0) {
        audio::play_effect({EffectShape::Triangle, 587.0F, 587.0F, 0.08F, 0.25F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 784.0F, 784.0F, 0.1F, 0.25F, 0.09F});
        duo::feel::pulse(0.4F);
    }
    if ((events & IBid) != 0) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    }
    if ((events & (ICall | TheyCall)) != 0) {
        // A roll of drums, then how it ended.
        audio::play_effect({EffectShape::Square, 196.0F, 147.0F, 0.25F, 0.3F, 0.0F});
        const bool good = _rules.handWon();
        audio::play_effect({EffectShape::Triangle, good ? 784.0F : 392.0F, good ? 1175.0F : 262.0F, 0.3F, 0.3F, 0.5F});
        duo::feel::pulse(0.8F);
    }
}

void LiarsGame::choose(int direction)
{
    audio::play_ui_sfx(audio::UiSfx::Navigate);
    if (_liar) {
        // It is before the least and after the most.
        Bid most;
        for (int face = FirstFace; face <= LastFace; ++face) {
            if (const Bid bid = {_rules.dice(), face}; _rules.allowed(bid)) {
                most = bid;
            }
        }
        if (most.count > 0) {
            _choice = direction > 0 ? _rules.least().value_or(most) : most;
            _liar   = false;
        }
        return;
    }
    Bid next = {_choice.count, _choice.face + direction};
    if (next.face > LastFace) {
        next = {next.count + 1, FirstFace};
    } else if (next.face < FirstFace) {
        next = {next.count - 1, LastFace};
    }
    if (_rules.allowed(next)) {
        _choice = next;
    } else {
        _liar = _rules.canCall();
    }
}

void LiarsGame::confirm()
{
    happen(_liar ? _rules.call() : _rules.bid(_choice));
}

void LiarsGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _time += Seconds;
    _since += Seconds;
    _since_roll += Seconds;
    if (!_rolled && _rules.phase() == Phase::Bidding && _shake.update(controls.now)) {
        roll();
    }
    const bool shown = _rules.phase() == Phase::Shown;
    if (shown && (_since >= ShownSeconds || (controls.ok && _since > LeastShown))) {
        happen(_rules.next());
    } else if (!shown && !_rolled && controls.ok) {
        roll();
    } else if (_rolled && !rolling() && _rules.myTurn()) {
        if (controls.previous || controls.next) {
            choose(controls.next ? 1 : -1);
        } else if (controls.ok) {
            confirm();
        }
    }
    if (auto news = _rules.takeNews()) {
        line.send(std::move(*news));
    }
}

void LiarsGame::receive(const duo::Message& message, duo::Line&)
{
    happen(_rules.receive(message));
}

/* --------------------------------- Drawing -------------------------------- */

void LiarsGame::drawMine(lgfx::LGFX_Sprite& canvas) const
{
    const bool shown = _rules.phase() != Phase::Bidding;
    const int count  = _rules.myDice();
    for (int index = 0; index < count; ++index) {
        const int x    = placeOf(index, count, MineEvery);
        int face       = _rules.mine()[static_cast<std::size_t>(index)];
        int y          = MineY;
        auto body      = White;
        const int beat = static_cast<int>(_since_roll * 16.0F);
        if (rolling()) {
            face = 1 + (face + beat + index * 2) % 6;
            y -= static_cast<int>(std::abs(std::sin(_since_roll * 9.0F + static_cast<float>(index))) * 9.0F);
        } else if (shown && (face == 1 || face == _rules.last().face)) {
            body = Gold;
        }
        drawDie(canvas, x, y, MineSize, face, body, Theme.text);
    }
}

void LiarsGame::drawTheir(lgfx::LGFX_Sprite& canvas) const
{
    const int count  = _rules.theirDice();
    const bool shown = _rules.phase() != Phase::Bidding;
    for (int index = 0; index < count; ++index) {
        if (shown) {
            const int face = _rules.their()[static_cast<std::size_t>(index)];
            drawDie(canvas, placeOf(index, count, MineEvery), 19, MineSize, face,
                    face == 1 || face == _rules.last().face ? Gold : White, Theme.text);
        } else {
            gfx::fillSmoothRoundRect(canvas, placeOf(index, count, 26) - 11, TheirY - 11, 22, 22, 6, Their);
            write(canvas, "?", placeOf(index, count, 26), TheirY, SmallFont, White, Their);
        }
    }
}

void LiarsGame::drawLast(lgfx::LGFX_Sprite& canvas, int y) const
{
    if (_rules.last().count == 0) {
        write(canvas, _rules.myTurn() ? "You begin" : "They begin", Middle, y, HeaderFont, Theme.text,
              Theme.background);
        return;
    }
    drawBid(canvas, _rules.lastIsMine() ? "You say " : "They say ", _rules.last(), y, Theme.text, Theme.background);
}

void LiarsGame::drawChoice(lgfx::LGFX_Sprite& canvas) const
{
    for (int face = FirstFace; face <= LastFace; ++face) {
        const int x       = placeOf(face - FirstFace, 5, FaceEvery);
        const bool chosen = face == _choice.face && !_liar;
        const bool open   = _rules.leastOf(face).has_value();
        if (chosen) {
            gfx::fillSmoothRoundRect(canvas, x - 20, FaceY - 20, 40, 40, 12, Mine);
        }
        drawDie(canvas, x, FaceY, FaceSize, face, open ? White : Empty, open ? Theme.text : Faded);
    }
    // PREV and NEXT go through all that can be said.
    canvas.fillTriangle(24, CountY, 36, CountY - 10, 36, CountY + 10, Theme.accent);
    canvas.fillTriangle(216, CountY, 204, CountY - 10, 204, CountY + 10, Theme.accent);
    if (_liar) {
        write(canvas, "I don't believe it", Middle, CountY, SmallFont, Theme.text, Theme.background);
    } else {
        write(canvas, (std::to_string(_choice.count) + " x").c_str(), Middle - 8, CountY, LargeFont, Theme.text,
              Theme.background, lgfx::textdatum_t::middle_right);
        drawDie(canvas, Middle + 24, CountY, 36, _choice.face, White, Theme.text);
    }
    const auto button = [&canvas](int x, const char* text, std::uint32_t color, bool open, bool chosen) {
        const int left = x - ButtonWide / 2;
        if (chosen) {
            gfx::fillSmoothRoundRect(canvas, left - 4, ButtonY - ButtonHigh / 2 - 4, ButtonWide + 8, ButtonHigh + 8, 21,
                                     Theme.text);
        }
        gfx::fillSmoothRoundRect(canvas, left, ButtonY - ButtonHigh / 2, ButtonWide, ButtonHigh, 17,
                                 open ? color : Empty);
        write(canvas, text, x, ButtonY, HeaderFont, open ? White : Faded, open ? color : Empty);
    };
    button(Middle - 54, "Liar!", Their, _rules.canCall(), _liar);
    button(Middle + 54, "Say it", Mine, _rules.allowed(_choice), !_liar);
}

void LiarsGame::drawShown(lgfx::LGFX_Sprite& canvas) const
{
    gfx::fillSmoothRoundRect(canvas, 8, 44, 224, 150, 26, Theme.surface);
    drawBid(canvas, _rules.lastIsMine() ? "You said " : "They said ", _rules.last(), 69, Theme.text, Theme.surface);
    // The sum comes after a moment.
    if (_since < 0.5F) {
        write(canvas, "Liar?", Middle, 128, LargeFont, Their, Theme.surface);
        return;
    }
    const int count        = _rules.countOf(_rules.last().face);
    const std::string have = count == 1 ? "There is 1" : "There are " + std::to_string(count);
    write(canvas, have.c_str(), Middle, 109, LargeFont, Theme.text, Theme.surface);
    const char* why = _rules.wasTrue() ? "It was true" : "It was a lie";
    write(canvas, why, Middle, 139, SmallFont, Theme.secondary, Theme.surface);
    write(canvas, _rules.handWon() ? "Your point" : "Their point", Middle, 168, HeaderFont,
          _rules.handWon() ? Mine : Their, Theme.surface);
}

void LiarsGame::draw(lgfx::LGFX_Sprite& canvas)
{
    canvas.fillScreen(Theme.background);
    // The points, beside the dice: theirs above, the own ones below.
    for (int index = 0; index < PointsToWin; ++index) {
        gfx::fillSmoothCircle(canvas, PointX, 10 + index * PointEvery, 5, index < _rules.theirPoints() ? Their : Empty);
        gfx::fillSmoothCircle(canvas, PointX, 230 - index * PointEvery, 5, index < _rules.points() ? Mine : Empty);
    }
    drawTheir(canvas);
    if (_rules.phase() != Phase::Bidding) {
        drawShown(canvas);
        drawMine(canvas);
        return;
    }
    if (!_rolled) {
        drawLast(canvas, LastY);
        // A cup that wants to be shaken.
        const float shake = std::sin(_time * 22.0F) * (std::fmod(_time, 1.6F) < 0.7F ? 5.0F : 0.0F);
        const int x       = Middle + static_cast<int>(std::lround(shake));
        gfx::fillSmoothRoundRect(canvas, x - 36, 72, 72, 84, 16, Their);
        gfx::fillSmoothRoundRect(canvas, x - 45, 142, 90, 16, 8, CupDark);
        drawDie(canvas, x, 106, 38, 5, White, Theme.text);
        write(canvas, "Shake, or OK, to roll", Middle, 190, HeaderFont, Theme.text, Theme.background);
        return;
    }
    if (_rules.myTurn()) {
        drawLast(canvas, LastY);
        drawChoice(canvas);
    } else {
        gfx::fillSmoothRoundRect(canvas, 8, 70, 224, 100, 26, Soft);
        if (_rules.last().count == 0) {
            write(canvas, "They begin", Middle, 102, TitleFont, Theme.text, Soft);
        } else {
            drawBid(canvas, "You say ", _rules.last(), 102, Theme.text, Soft);
        }
        const std::string dots(1 + static_cast<std::size_t>(_time * 2.5F) % 3U, '.');
        write(canvas, ("They are thinking" + dots).c_str(), 42, 142, SmallFont, Theme.secondary, Soft,
              lgfx::textdatum_t::middle_left);
    }
    drawMine(canvas);
}

void LiarsGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    // All the dice count, and a one is any face.
    write(canvas, "How many, in all ten dice?", Middle, 14, SmallFont, Theme.text, Theme.background);
    for (int index = 0; index < 5; ++index) {
        const int x     = placeOf(index, 5, 34);
        const bool seen = std::fmod(seconds, 3.0F) > 1.5F;
        if (seen) {
            constexpr int Faces[] = {4, 2, 1, 6, 4};
            drawDie(canvas, x, 50, 28, Faces[index], Faces[index] == 1 || Faces[index] == 4 ? Gold : White, Theme.text);
        } else {
            gfx::fillSmoothRoundRect(canvas, x - 14, 36, 28, 28, 7, Their);
            write(canvas, "?", x, 50, HeaderFont, White, Their);
        }
        constexpr int Own[] = {3, 4, 6, 1, 2};
        drawDie(canvas, x, 86, 28, Own[index], Own[index] == 1 || Own[index] == 4 ? Gold : White, Theme.text);
    }
    drawBid(canvas, "I say ", {5, 4}, 122, Theme.text, Theme.background);
    drawDie(canvas, 44, 156, 24, 1, Gold, Theme.text);
    write(canvas, "counts as any face", 64, 156, SmallFont, Theme.text, Theme.background,
          lgfx::textdatum_t::middle_left);
}

}  // namespace liars_dice
