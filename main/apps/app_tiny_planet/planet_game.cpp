/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "planet_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr int PlanetY       = Middle + 8;
constexpr float PlanetSize  = 24.0F;
constexpr float LastSeconds = 10.0F;

constexpr std::uint32_t Space                 = 0x6D67A8;
constexpr std::uint32_t Star                  = 0xA7A1DA;
constexpr std::uint32_t BrightStar            = 0xF3E7B3;
constexpr std::uint32_t Dark                  = 0x3B3668;
constexpr std::uint32_t Sea                   = 0x8FC7EA;
constexpr std::uint32_t Land                  = 0x9BD39A;
constexpr std::uint32_t Ring                  = 0x8A84C6;
constexpr std::uint32_t White                 = 0xFFFFFF;
constexpr std::uint32_t Danger                = 0xFFB3BC;
constexpr std::array<std::uint32_t, 6> Colors = {0xF6C453, 0xF29BAE, 0x7CC7B4, 0xF2A66B, 0xA9CF7F, 0xC9B3F2};
constexpr std::array<std::uint32_t, 6> Marks  = {0xE3A650, 0xE07A90, 0x5BAE9A, 0xDB8A4C, 0x88B45E, 0xA98FDD};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

std::uint32_t scatter(int column, int row)
{
    auto value = static_cast<std::uint32_t>(column) * 374761393U + static_cast<std::uint32_t>(row) * 668265263U;
    value      = (value ^ (value >> 13U)) * 1274126177U;
    return value ^ (value >> 16U);
}

void drawFace(lgfx::LGFX_Sprite& canvas, int x, int y, float radius, bool happy, float open)
{
    const int eye    = std::max(1, rounded(radius * 0.11F));
    const int across = rounded(radius * 0.34F);
    for (const int side : {-1, 1}) {
        canvas.fillSmoothCircle(x + side * across, y - rounded(radius * 0.05F), eye, Dark);
        if (!happy) {
            canvas.drawWideLine(x + side * rounded(radius * 0.16F), y - rounded(radius * 0.22F),
                                x + side * rounded(radius * 0.52F), y - rounded(radius * 0.4F),
                                std::max(1.0F, radius * 0.05F), Dark);
        }
    }
    if (open > 0.0F) {
        canvas.fillSmoothCircle(x, y + rounded(radius * 0.32F), std::max(1, rounded(radius * 0.22F * open)), Dark);
        return;
    }
    const int outer = std::max(2, rounded(radius * 0.3F));
    const int inner = std::max(1, outer - std::max(1, rounded(radius * 0.1F)));
    const int mouth = y + rounded(radius * (happy ? 0.12F : 0.6F));
    // M5GFX cannot draw an arc that is wholly above or below the screen.
    if (mouth + outer < 0 || mouth - outer >= ScreenSize) {
        return;
    }
    if (happy) {
        canvas.fillArc(x, mouth, outer, inner, 25.0F, 155.0F, Dark);
    } else {
        canvas.fillArc(x, mouth, outer, inner, 205.0F, 335.0F, Dark);
    }
}

// The large ones have a dark border and are angry.
void drawBody(lgfx::LGFX_Sprite& canvas, int x, int y, float radius, int look, bool edible)
{
    const auto color = static_cast<std::size_t>(look) % Colors.size();
    if (!edible) {
        canvas.fillSmoothCircle(x, y, rounded(radius) + 4, Dark);
    }
    const bool ringed = look >= 6;
    if (ringed && edible) {
        canvas.drawWideLine(x - rounded(radius * 1.5F), y + rounded(radius * 0.4F), x + rounded(radius * 1.5F),
                            y - rounded(radius * 0.4F), std::max(1.0F, radius * 0.13F), Marks[color]);
    }
    canvas.fillSmoothCircle(x, y, rounded(radius), Colors[color]);
    for (const auto& [side, height, size] :
         {std::array<float, 3>{-0.5F, -0.5F, 0.17F}, {0.58F, 0.38F, 0.14F}, {0.25F, -0.66F, 0.12F}}) {
        if (radius * size >= 1.0F) {
            canvas.fillSmoothCircle(x + rounded(radius * side), y + rounded(radius * height), rounded(radius * size),
                                    Marks[color]);
        }
    }
    drawFace(canvas, x, y, radius, edible, 0.0F);
}

void drawWorld(lgfx::LGFX_Sprite& canvas, int x, int y, float radius, float turn, bool hurt, float open)
{
    canvas.fillSmoothCircle(x, y, rounded(radius) + 3, White);
    canvas.fillSmoothCircle(x, y, rounded(radius), Sea);
    // They go around with it, always inside.
    for (const auto& [degrees, away, size] : {std::array<float, 3>{0.0F, 0.6F, 0.36F},
                                              {38.0F, 0.68F, 0.26F},
                                              {150.0F, 0.62F, 0.33F},
                                              {195.0F, 0.72F, 0.2F},
                                              {265.0F, 0.68F, 0.27F}}) {
        const auto place = motion_game::around(degrees + turn, radius * away, x, y);
        canvas.fillSmoothCircle(place.x, place.y, rounded(radius * size), Land);
    }
    drawFace(canvas, x, y, radius, !hurt, open);
}

}  // namespace

namespace tiny_planet {

void PlanetGame::start()
{
    _time       = 0.0F;
    _sky        = {};
    _row        = 0;
    _row_left   = 0.0F;
    _mouth_open = 0.0F;
    _dust.clear();
    _rules.start(GetHAL().randomU32());
    _scale = PlanetSize / _rules.radius();
}

void PlanetGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _mouth_open = std::max(0.0F, _mouth_open - Seconds * 5.0F);
    _row_left   = std::max(0.0F, _row_left - Seconds);
    if (_row_left <= 0.0F) {
        _row = 0;
    }
    showEvents(_rules.step(controls.motion.tiltX(), controls.motion.tiltY(), controls.okTapped, Seconds));
    // It is seen to grow, then the picture follows.
    _scale += (PlanetSize / _rules.radius() - _scale) * std::min(1.0F, Seconds * 1.5F);
    const Vector moved = {_rules.speed().x * _scale * Seconds, _rules.speed().y * _scale * Seconds};
    _sky.x += moved.x * 0.35F;
    _sky.y += moved.y * 0.35F;
    _dust.step(Seconds, 0.0F, 2.0F);
}

void PlanetGame::showEvents(std::uint8_t events)
{
    using audio::EffectShape;
    const Body& last = _rules.lastBody();
    const float x    = last.place.x * _scale;
    const float y    = last.place.y * _scale;
    if ((events & Grown) != 0) {
        _row             = std::min(_row + 1, 12);
        _row_left        = 1.5F;
        _mouth_open      = 1.0F;
        const float tone = 392.0F * std::pow(2.0F, static_cast<float>(_row) / 12.0F);
        audio::play_effect({EffectShape::Sine, tone, tone * 1.5F, 0.09F, 0.3F, 0.0F});
        _dust.burst(x, y, 6, 90.0F, 0.5F, 4.0F, Colors[last.look % Colors.size()], GetHAL().randomU32());
    }
    if ((events & Hit) != 0) {
        _row = 0;
        audio::play_effect({EffectShape::Noise, 900.0F, 200.0F, 0.35F, 0.4F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 330.0F, 110.0F, 0.35F, 0.35F, 0.0F});
        _dust.burst(x * 0.5F, y * 0.5F, 14, 170.0F, 0.8F, 6.0F, Sea, GetHAL().randomU32());
    }
    if ((events & Pulled) != 0) {
        audio::play_effect({EffectShape::Sine, 220.0F, 660.0F, 0.5F, 0.3F, 0.0F});
    }
}

std::string PlanetGame::summary() const
{
    if (_rules.radius() < SmallestRadius) {
        return "Too small to go on";
    }
    return std::to_string(_rules.eaten()) + " worlds eaten";
}

/* --------------------------------- Drawing -------------------------------- */

void PlanetGame::drawStars(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Space);
    constexpr int Cell    = 46;
    constexpr int Columns = ScreenSize / Cell + 3;
    const auto left       = static_cast<int>(std::floor(_sky.x / Cell)) - 1;
    const auto top        = static_cast<int>(std::floor(_sky.y / Cell)) - 1;
    for (int row = top; row < top + Columns; ++row) {
        for (int column = left; column < left + Columns; ++column) {
            const std::uint32_t kind = scatter(column, row);
            const int x              = column * Cell + static_cast<int>(kind % 40U) - rounded(_sky.x);
            const int y              = row * Cell + static_cast<int>((kind >> 8U) % 40U) - rounded(_sky.y);
            if ((kind >> 16U) % 5U == 0U) {
                canvas.fillSmoothCircle(x, y, 3, BrightStar);
            } else {
                canvas.fillSmoothCircle(x, y, 1 + static_cast<int>((kind >> 20U) % 2U), Star);
            }
        }
    }
}

void PlanetGame::drawBodies(lgfx::LGFX_Sprite& canvas, bool large) const
{
    for (const auto& body : _rules.bodies()) {
        if (_rules.edible(body) == large) {
            continue;
        }
        const int x        = Middle + rounded(body.place.x * _scale);
        const int y        = PlanetY + rounded(body.place.y * _scale);
        const float radius = body.radius * _scale;
        const int reach    = rounded(radius * 1.6F) + 5;
        if (x > -reach && x < ScreenSize + reach && y > -reach && y < ScreenSize + reach) {
            drawBody(canvas, x, y, radius, body.look, !large);
        }
    }
}

void PlanetGame::drawPlanet(lgfx::LGFX_Sprite& canvas) const
{
    // Blinks while nothing can hurt it.
    if (_rules.hurt() && static_cast<int>(_time * 10.0F) % 2 == 0) {
        return;
    }
    drawWorld(canvas, Middle, PlanetY, _rules.radius() * _scale, _time * 25.0F, _rules.hurt(), _mouth_open);
}

void PlanetGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillSmoothRoundRect(Middle - 48, 5, 96, 24, 12, Theme.background);
    write(canvas, scoreText(_rules.score()).c_str(), Middle, 17, SmallFont, Theme.text, Theme.background);
    // The strong pull: full when it is ready.
    const float ready = _rules.pullLeft() > 0.0F ? _rules.pullLeft() / PullSeconds : _rules.pullReady();
    canvas.fillSmoothCircle(18, 17, 12, Theme.background);
    canvas.fillSmoothCircle(18, 17, std::max(1, rounded(9.0F * ready)), ready >= 1.0F ? BrightStar : Theme.accent);
    const float left  = _rules.secondsLeft();
    const bool ending = left <= LastSeconds;
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), ScreenSize - 8, 17, SmallFont,
          ending ? Danger : White, Space, lgfx::textdatum_t::middle_right);
}

void PlanetGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawStars(canvas);
    if (_rules.pullLeft() > 0.0F) {
        // Rings that close on the planet.
        for (int ring = 0; ring < 3; ++ring) {
            const float part = std::fmod(_time * 1.6F + static_cast<float>(ring) / 3.0F, 1.0F);
            const int radius = rounded(_rules.radius() * _scale * (PullReach - (PullReach - 1.0F) * part));
            canvas.fillArc(Middle, PlanetY, radius, radius - 3, 0.0F, 360.0F, Ring);
        }
    }
    drawBodies(canvas, true);
    drawBodies(canvas, false);
    for (const auto& item : _dust.items()) {
        if (item.alive()) {
            canvas.fillSmoothCircle(Middle + rounded(item.x), PlanetY + rounded(item.y),
                                    std::max(1, rounded(item.currentRadius())), item.color);
        }
    }
    drawPlanet(canvas);
    drawTop(canvas);
}

void PlanetGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y = 92;
    canvas.fillSmoothRoundRect(24, 24, 192, 140, 26, Space);
    // It eats the small one and leaves the large one alone.
    const float part = std::fmod(seconds / 2.6F, 1.0F);
    const float gone = std::min(1.0F, part / 0.6F);
    const float grow = part > 0.6F ? 1.0F + 0.25F * std::min(1.0F, (part - 0.6F) * 8.0F) : 1.0F;
    if (gone < 1.0F) {
        drawBody(canvas, 52 + rounded(gone * 40.0F), Y + 24 - rounded(gone * 16.0F), 10.0F, 1, true);
    }
    drawBody(canvas, 176, Y - 26, 29.0F, 3, false);
    drawWorld(canvas, 112 - rounded(8.0F * gone), Y + 10, 21.0F * grow, seconds * 25.0F, false,
              gone > 0.75F && gone < 1.0F ? 1.0F : 0.0F);
}

}  // namespace tiny_planet
