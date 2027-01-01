/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "turn_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/gfx/image.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int Middle             = 120;
constexpr float Pi               = 3.14159265F;
constexpr std::uint32_t InkColor = 0x4C3420;
constexpr std::uint32_t CoinEdge = 0x8A5614;
constexpr int CoinSize           = 136;

constexpr std::array<std::uint32_t, your_turn::MaximumPlayers> PlayerColors = {
    0xF58E9C, 0x7FC4F2, 0x8FD694, 0xC3A3F0, 0xFFB55C, 0x72D2C8, 0xF49BD0, 0xC9C860,
};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont NumberFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont ClockFont{&font_noto_sans_semibold_64};

// The second color where the part is 1.
std::uint32_t mix(std::uint32_t first, std::uint32_t second, float part)
{
    std::uint32_t result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const auto from = static_cast<float>(first >> shift & 0xFFU);
        const auto to   = static_cast<float>(second >> shift & 0xFFU);
        result |= static_cast<std::uint32_t>(std::lround(from + (to - from) * part)) << shift;
    }
    return result;
}

std::uint32_t playerColor(int player)
{
    return PlayerColors[static_cast<std::size_t>(player) % PlayerColors.size()];
}

void drawPlayer(int player, int x, int y, int radius, std::uint32_t background, float faded)
{
    auto& canvas     = GetHAL().gfxCanvas();
    const auto color = mix(playerColor(player), background, faded);
    gfx::fillSmoothCircle(canvas, x, y, radius, color);
    write(canvas, std::to_string(player + 1).c_str(), x, y, radius < 20 ? TitleFont : NumberFont,
          mix(InkColor, background, faded), color);
}

std::string timeText(std::uint32_t milliseconds, bool up)
{
    // A limit shows 0:00 only at the end.
    const unsigned seconds = (milliseconds + (up ? 999U : 0U)) / 1000U;
    char text[16]          = {};
    std::snprintf(text, sizeof(text), "%u:%02u", seconds / 60U, seconds % 60U);
    return text;
}

std::unique_ptr<lgfx::LGFX_Sprite> loadSide(const gfx_image_dsc_t& image)
{
    auto side = motion_game::createSprite(CoinSize, CoinSize);
    if (side != nullptr) {
        gfx::drawImage(*side, image, 0, 0);
    }
    return side;
}

// Flattened to a height, around a middle line. The corners of the picture are left out.
void drawFlattened(lgfx::LGFX_Sprite& canvas, lgfx::LGFX_Sprite& side, int middle, int height)
{
    const auto* source             = static_cast<const std::uint16_t*>(side.getBuffer());
    auto* target                   = static_cast<std::uint16_t*>(canvas.getBuffer());
    const std::uint16_t background = source[0];
    for (int row = 0; row < height; ++row) {
        const int y = middle - height / 2 + row;
        if (y < 0 || y >= canvas.height()) {
            continue;
        }
        const auto* first = source + (row * 2 + 1) * CoinSize / (height * 2) * CoinSize;
        const auto* last  = first + CoinSize;
        int x             = Middle - CoinSize / 2;
        for (; first != last && *first == background; ++first) {
            ++x;
        }
        for (; last != first && last[-1] == background; --last) {
        }
        // The soft pixels of its border would be seen on the thickness.
        if (height < CoinSize && last - first > 4) {
            first += 2;
            last -= 2;
            x += 2;
        }
        std::copy(first, last, target + y * canvas.width() + x);
    }
}

}  // namespace

namespace your_turn {

void drawSetup(const char* title, const std::vector<Field>& fields, std::size_t selected, bool last)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    write(canvas, title, Middle, 24, TitleFont, Theme.secondary, Theme.background);
    for (std::size_t index = 0; index < fields.size(); ++index) {
        const int y      = 66 + 78 * static_cast<int>(index);
        const auto color = index == selected ? Theme.accent : Theme.surface;
        write(canvas, fields[index].title, Middle, y - 13, SmallFont, Theme.secondary, Theme.background);
        gfx::fillSmoothRoundRect(canvas, 16, y, 208, 40, 18, color);
        write(canvas, fields[index].value.c_str(), Middle, y + 20, TitleFont,
              index == selected ? 0xFFFFFFU : Theme.text, color);
    }
    write(canvas, last ? "OK to start" : "Arrows change, OK goes on", Middle, 216, SmallFont, Theme.secondary,
          Theme.background);
}

Coin::Coin() : _heads(loadSide(image_coin_heads)), _tails(loadSide(image_coin_tails))
{
}

Coin::~Coin() = default;

void Coin::draw(float half_turns, float height, const char* label, const std::string& hint) const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    const float turn = std::cos(half_turns * Pi);
    const int y      = 94 - static_cast<int>(std::lround(height));
    const int shadow = 52 - static_cast<int>(std::lround(height));
    canvas.fillEllipse(Middle, 170, std::max(16, shadow), 5, Theme.track);
    const int size = std::max(6, static_cast<int>(std::lround(std::abs(turn) * static_cast<float>(CoinSize))));
    if (size < CoinSize) {
        // Its thickness, seen from the side.
        canvas.fillEllipse(Middle, y, CoinSize / 2 - 1, size / 2 + 3, CoinEdge);
    }
    const auto& side = turn > 0.0F ? _heads : _tails;
    if (side != nullptr && size > 8) {
        drawFlattened(canvas, *side, y, size);
    }
    write(canvas, label, Middle, 196, LargeFont, Theme.text, Theme.background);
    write(canvas, hint.c_str(), Middle, 224, SmallFont, Theme.secondary, Theme.background);
}

void drawPlayers(int players, int lit, bool stopped)
{
    constexpr int CenterY = 108;
    auto& canvas          = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    const auto background =
        stopped && lit >= 0 ? mix(playerColor(lit), 0xFFFFFF, 0.55F) : std::uint32_t{Theme.background};
    canvas.fillScreen(background);
    for (int player = 0; player < players; ++player) {
        const auto place =
            motion_game::around(360.0F * static_cast<float>(player) / static_cast<float>(players), 76, Middle, CenterY);
        drawPlayer(player, place.x, place.y, player == lit ? 29 : 23, background,
                   stopped && lit >= 0 && player != lit ? 0.6F : 0.0F);
    }
    if (lit >= 0) {
        write(canvas, std::to_string(lit + 1).c_str(), Middle, CenterY, ClockFont, InkColor, background);
    } else {
        write(canvas, std::to_string(players).c_str(), Middle, CenterY - 10, LargeFont, Theme.text, background);
        write(canvas, "players", Middle, CenterY + 16, SmallFont, Theme.secondary, background);
    }
    if (lit < 0 || stopped) {
        write(canvas, lit < 0 ? "Arrows change, OK draws" : "OK to draw again", Middle, 226, SmallFont,
              lit < 0 ? Theme.secondary : InkColor, background);
    }
}

void drawTeams(const std::vector<std::vector<int>>& teams, int shown)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    const int count     = static_cast<int>(teams.size());
    const int row       = count == 2 ? 76 : (count == 3 ? 64 : 50);
    const int top       = 104 - row * count / 2;
    std::size_t largest = 0;
    for (const auto& team : teams) {
        largest = std::max(largest, team.size());
    }
    for (int index = 0; index < count; ++index) {
        const auto& team = teams[static_cast<std::size_t>(index)];
        const int y      = top + row * index + row / 2;
        gfx::fillSmoothRoundRect(canvas, 12, y - row / 2 + 4, 216, row - 8, 20, Theme.surface);
        const char name[2] = {static_cast<char>('A' + index), 0};
        write(canvas, name, 36, y, LargeFont, Theme.secondary, Theme.surface);
        for (std::size_t place = 0; place < team.size(); ++place) {
            // One for each team in turn, as when they are called.
            if (static_cast<int>(place) * count + index < shown) {
                drawPlayer(team[place], 78 + 42 * static_cast<int>(place), y, 18, Theme.surface, 0.0F);
            }
        }
    }
    write(canvas, "OK to mix again", Middle, 222, SmallFont, Theme.secondary, Theme.background);
}

void drawClock(const TurnClock& clock)
{
    constexpr int BarX     = 28;
    constexpr int BarWidth = 184;
    constexpr int BarSize  = 14;
    auto& canvas           = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    const auto color      = playerColor(clock.player());
    const auto background = mix(color, 0xFFFFFF, clock.over() ? 0.0F : 0.5F);
    canvas.fillScreen(background);
    write(canvas, ("Player " + std::to_string(clock.player() + 1)).c_str(), Middle, 30, NumberFont, InkColor,
          background);
    gfx::fillSmoothRoundRect(canvas, 16, 54, 208, 92, 24, Theme.surface);
    const bool limited = clock.limit() > 0;
    if (clock.over()) {
        write(canvas, "Time is up", Middle, 100, LargeFont, InkColor, Theme.surface);
    } else {
        write(canvas, timeText(limited ? clock.left() : clock.elapsed(), limited).c_str(), Middle, 100, ClockFont,
              InkColor, Theme.surface);
    }
    if (limited) {
        const float part = static_cast<float>(clock.left()) / static_cast<float>(clock.limit() * 1000);
        gfx::fillSmoothRoundRect(canvas, BarX, 160, BarWidth, BarSize, BarSize / 2, mix(background, InkColor, 0.12F));
        if (const int width = static_cast<int>(std::lround(part * BarWidth)); width > 0) {
            gfx::fillSmoothRoundRect(canvas, BarX, 160, std::max(BarSize, width), BarSize, BarSize / 2,
                                     mix(color, InkColor, 0.25F));
        }
    }
    const int next = (clock.player() + 1) % clock.players();
    write(canvas, ("OK for player " + std::to_string(next + 1)).c_str(), Middle, 197, SmallFont, InkColor, background);
    write(canvas, "PREV back, NEXT pause", Middle, 220, SmallFont, mix(InkColor, background, 0.3F), background);
}

void drawTotals(const TurnClock& clock)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    write(canvas, "Paused", Middle, 22, TitleFont, Theme.secondary, Theme.background);
    const int rows = (clock.players() + 1) / 2;
    const int top  = 122 - 21 * rows;
    for (int player = 0; player < clock.players(); ++player) {
        // The first ones on the left, from top to bottom.
        const int x = player < rows ? 12 : 124;
        const int y = top + 42 * (player % rows);
        gfx::fillSmoothRoundRect(canvas, x, y, 104, 38, 19, Theme.surface);
        drawPlayer(player, x + 19, y + 19, 16, Theme.surface, 0.0F);
        write(canvas, timeText(clock.total(player), false).c_str(), x + 68, y + 19, TitleFont,
              player == clock.player() ? Theme.text : Theme.secondary, Theme.surface);
    }
    write(canvas, "OK to go on", Middle, 222, SmallFont, Theme.secondary, Theme.background);
}

}  // namespace your_turn
