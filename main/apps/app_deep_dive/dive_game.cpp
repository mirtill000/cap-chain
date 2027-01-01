/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "dive_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::drawDot;
using motion_game::shows;
using motion_game::write;

namespace {

constexpr int Middle = 120;
// The submarine is a little above the middle: what matters is under it.
constexpr float SubY       = 102.0F;
constexpr float WallEvery  = 7.0F;
constexpr int WaveDots     = 60;
constexpr int AirLeft      = 14;
constexpr int AirWidth     = 150;
constexpr int TopY         = 16;
constexpr float AlarmFrom  = 10.0F;
constexpr float EyesFrom   = 120.0F;
constexpr float LeastShown = 0.03F;

constexpr std::uint32_t Abyss    = 0x000000;
constexpr std::uint32_t Water    = 0x0B2A3A;
constexpr std::uint32_t NearLamp = 0x143F55;
constexpr std::uint32_t Wall     = 0x62E0E8;
constexpr std::uint32_t Wave     = 0x2C8C99;
constexpr std::uint32_t Gold     = 0xFFD36B;
constexpr std::uint32_t Monster  = 0xFF7A6B;
constexpr std::uint32_t Tooth    = 0xFFF4E3;
constexpr std::uint32_t AirBlue  = 0x9BE7FF;
constexpr std::uint32_t Body     = 0xF6C453;
constexpr std::uint32_t BodyDark = 0xC98A2B;
constexpr std::uint32_t Glass    = 0xBFF1FF;
constexpr std::uint32_t White    = 0xFFFFFF;
constexpr std::uint32_t Panel    = 0x15303C;
constexpr std::uint32_t Alert    = 0xFF6B6B;

const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

// On black, a color that is going out.
std::uint32_t faded(std::uint32_t color, float part)
{
    const auto strength = static_cast<std::uint32_t>(std::clamp(part, 0.0F, 1.0F) * 256.0F);
    return ((color >> 16U) * strength >> 8U) << 16U | ((color >> 8U & 0xFFU) * strength >> 8U) << 8U |
           ((color & 0xFFU) * strength >> 8U);
}

void drawSubmarine(lgfx::LGFX_Sprite& canvas, float x, float y, bool left, float turn)
{
    const float way = left ? -1.0F : 1.0F;
    const int at_x  = rounded(x);
    const int at_y  = rounded(y);
    // Propeller, tower, hull, window.
    drawDot(canvas, x - way * 14.0F, y - 4.0F * std::sin(turn), 2.5F, Glass);
    drawDot(canvas, x - way * 14.0F, y + 4.0F * std::sin(turn), 2.5F, Glass);
    gfx::fillSmoothRoundRect(canvas, at_x - 4, at_y - 13, 8, 9, 3, BodyDark);
    gfx::fillSmoothRoundRect(canvas, at_x - 13, at_y - 7, 26, 15, 7, Body);
    drawDot(canvas, x + way * 5.0F, y, 4.5F, BodyDark);
    drawDot(canvas, x + way * 5.0F, y, 3.0F, Glass);
}

// Seen by the sonar: outline and teeth.
void drawFish(lgfx::LGFX_Sprite& canvas, float x, float y, bool left, float part)
{
    const float way  = left ? -1.0F : 1.0F;
    const auto color = faded(Monster, part);
    drawDot(canvas, x - way * 11.0F, y - 4.0F, 4.0F, color);
    drawDot(canvas, x - way * 11.0F, y + 4.0F, 4.0F, color);
    drawDot(canvas, x, y, 10.0F, color);
    drawDot(canvas, x + way * 2.0F, y - 3.0F, 3.0F, faded(Tooth, part));
    drawDot(canvas, x + way * 3.0F, y - 3.0F, 1.5F, Abyss);
    for (int tooth = 0; tooth < 3; ++tooth) {
        drawDot(canvas, x + way * (2.0F + 3.0F * static_cast<float>(tooth)), y + 4.0F, 1.5F, faded(Tooth, part));
    }
}

}  // namespace

namespace deep_dive {

void DiveGame::start()
{
    _rules.start(GetHAL().randomU32());
    _bubbles.clear();
    _camera = _rules.place();
    _time   = 0.0F;
    _alarm  = 0.0F;
    _left   = false;
}

void DiveGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _bubbles.step(Seconds, -40.0F, 1.5F);
    showEvents(_rules.step({controls.motion.tiltX(), controls.motion.tiltY()}, controls.okTapped, Seconds));
    if (std::abs(_rules.speed().x) > 6.0F) {
        _left = _rules.speed().x < 0.0F;
    }
    const float follow = std::min(1.0F, Seconds * 7.0F);
    _camera.x += (_rules.place().x - _camera.x) * follow;
    _camera.y += (_rules.place().y - _camera.y) * follow;
    if (_rules.air() < AlarmFrom) {
        _alarm -= Seconds;
        if (_alarm <= 0.0F) {
            _alarm = 0.35F + _rules.air() * 0.07F;
            audio::play_effect({EffectShape::Triangle, 740.0F, 740.0F, 0.05F, 0.25F, 0.0F});
        }
    } else {
        _alarm = 0.0F;
    }
}

void DiveGame::showEvents(std::uint16_t events)
{
    const auto& last = _rules.lastPlace();
    if ((events & Pinged) != 0) {
        audio::play_effect({EffectShape::Sine, 1480.0F, 1400.0F, 0.5F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1480.0F, 1380.0F, 0.5F, 0.08F, 0.45F});
    }
    if ((events & Woken) != 0) {
        audio::play_effect({EffectShape::Triangle, 95.0F, 62.0F, 0.5F, 0.35F, 0.25F});
    }
    if ((events & Bumped) != 0) {
        audio::play_effect({EffectShape::Noise, 500.0F, 150.0F, 0.18F, 0.35F, 0.0F});
        _bubbles.burst(last.x, last.y, 6, 50.0F, 0.9F, 3.0F, AirBlue, GetHAL().randomU32());
    }
    if ((events & Bitten) != 0) {
        audio::play_effect({EffectShape::Square, 190.0F, 70.0F, 0.3F, 0.35F, 0.0F});
        audio::play_effect({EffectShape::Noise, 1400.0F, 300.0F, 0.25F, 0.35F, 0.0F});
        _bubbles.burst(last.x, last.y, 14, 90.0F, 1.1F, 4.5F, AirBlue, GetHAL().randomU32());
    }
    if ((events & Air) != 0) {
        audio::play_effect({EffectShape::Sine, 400.0F, 900.0F, 0.22F, 0.3F, 0.0F});
        _bubbles.burst(last.x, last.y, 8, 60.0F, 0.8F, 3.0F, AirBlue, GetHAL().randomU32());
    }
    if ((events & Pearl) != 0) {
        audio::play_effect({EffectShape::Triangle, 988.0F, 988.0F, 0.07F, 0.25F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 1319.0F, 1319.0F, 0.15F, 0.25F, 0.07F});
        _bubbles.burst(last.x, last.y, 8, 70.0F, 0.6F, 3.0F, Gold, GetHAL().randomU32());
    }
}

std::string DiveGame::summary() const
{
    const int pearls = _rules.pearls();
    return std::to_string(_rules.metres()) + " m, " + std::to_string(pearls) + (pearls == 1 ? " pearl" : " pearls");
}

/* --------------------------------- Drawing -------------------------------- */

void DiveGame::drawCave(lgfx::LGFX_Sprite& canvas) const
{
    const float left  = static_cast<float>(Middle) - _camera.x;
    const float top   = SubY - _camera.y;
    const Vector sub  = _rules.place();
    const float sub_y = sub.y + top;
    // The lamp does not go through the rock.
    const auto light = [&](float radius, std::uint32_t color) {
        for (int row = rounded(sub_y - radius); row <= rounded(sub_y + radius); ++row) {
            const float down  = static_cast<float>(row) - sub_y;
            const float reach = std::sqrt(std::max(0.0F, radius * radius - down * down));
            const float y     = static_cast<float>(row) - top;
            const int from    = rounded(std::max(sub.x - reach, _rules.leftWall(y)) + left);
            const int to      = rounded(std::min(sub.x + reach, _rules.rightWall(y)) + left);
            if (to > from && y > -20.0F) {
                canvas.fillRect(from, row, to - from, 1, color);
            }
        }
    };
    light(LampRadius, Water);
    light(LampRadius * 0.68F, NearLamp);

    for (const auto& ping : _rules.pings()) {
        const float radius = ping.age * PingSpeed;
        if (ping.age < 0.0F || radius > PingReach) {
            continue;
        }
        const auto color = faded(Wave, 1.0F - radius / PingReach);
        for (int dot = 0; dot < WaveDots; ++dot) {
            const float angle = 6.2831853F * static_cast<float>(dot) / WaveDots;
            const float y     = ping.from.y + std::sin(angle) * radius;
            const float x     = ping.from.x + std::cos(angle) * radius;
            if (x > _rules.leftWall(y) && x < _rules.rightWall(y)) {
                drawDot(canvas, x + left, y + top, 1.7F, color);
            }
        }
    }

    // From whole places of the cave, so that the dots do not slide along the walls.
    const float first = std::floor((-4.0F - top) / WallEvery) * WallEvery;
    for (float y = first; y + top < 244.0F; y += WallEvery) {
        for (const float x : {_rules.leftWall(y), _rules.rightWall(y)}) {
            const float away = std::hypot(x - sub.x, y - sub.y);
            const float lamp = std::clamp((LampRadius + 8.0F - away) / 16.0F, 0.0F, 0.8F);
            const float part = std::max(_rules.shown({x, y}), lamp);
            if (part > LeastShown && shows(x + left, y + top, 4.0F)) {
                drawDot(canvas, x + left, y + top, 1.6F + 1.6F * part, faded(Wall, part));
            }
        }
    }
}

void DiveGame::drawThings(lgfx::LGFX_Sprite& canvas) const
{
    const float left = static_cast<float>(Middle) - _camera.x;
    const float top  = SubY - _camera.y;
    for (const auto& thing : _rules.things()) {
        const float x = thing.place.x + left;
        const float y = thing.place.y + top;
        if (thing.kind == Kind::Nothing || !shows(x, y, 16.0F)) {
            continue;
        }
        const float away = std::hypot(thing.place.x - _rules.place().x, thing.place.y - _rules.place().y);
        const float part =
            std::max(_rules.shown(thing.place), std::clamp((LampRadius + 10.0F - away) / 14.0F, 0.0F, 1.0F));
        // Each one shines in its own time.
        const float glow = 0.38F + 0.17F * std::sin(_time * 2.3F + thing.goal.y);
        switch (thing.kind) {
            case Kind::Pearl:
                if (part > LeastShown) {
                    drawDot(canvas, x, y, 7.0F, faded(White, part));
                    drawDot(canvas, x, y, 5.5F, faded(Gold, std::max(part, glow)));
                    drawDot(canvas, x - 2.0F, y - 2.0F, 1.6F, faded(White, part));
                } else {
                    drawDot(canvas, x, y, 3.0F, faded(Gold, glow));
                }
                break;
            case Kind::Fish:
                if (part > LeastShown) {
                    drawFish(canvas, x, y, thing.left, part);
                } else if (thing.awake > 0.0F && away < EyesFrom) {
                    drawDot(canvas, x - 4.0F, y - 2.0F, 2.0F, Monster);
                    drawDot(canvas, x + 4.0F, y - 2.0F, 2.0F, Monster);
                }
                // The same light of a pearl, from afar.
                drawDot(canvas, x + (thing.left ? -8.0F : 8.0F), y - 14.0F, 3.0F, faded(Gold, glow));
                break;
            case Kind::Bubble:
                if (part > LeastShown) {
                    drawDot(canvas, x, y, 9.0F, faded(AirBlue, part));
                    drawDot(canvas, x, y, 7.0F, faded(Water, part));
                    drawDot(canvas, x - 3.0F, y - 3.0F, 2.0F, faded(White, part));
                }
                break;
            default:
                break;
        }
    }
}

void DiveGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    const bool low = _rules.air() < AlarmFrom;
    write(canvas, std::to_string(_rules.score()).c_str(), 226, TopY, HeaderFont, White, Abyss,
          lgfx::textdatum_t::middle_right);
    gfx::fillSmoothRoundRect(canvas, AirLeft - 3, TopY - 7, AirWidth + 6, 14, 7, Panel);
    const int width = rounded(static_cast<float>(AirWidth) * _rules.air() / MostAir);
    if (width > 0) {
        gfx::fillSmoothRoundRect(canvas, AirLeft, TopY - 4, std::max(8, width), 8, 4,
                                 low && static_cast<int>(_time * 6.0F) % 2 == 0 ? Alert : AirBlue);
    }
}

void DiveGame::draw(lgfx::LGFX_Sprite& canvas)
{
    canvas.fillScreen(Abyss);
    drawCave(canvas);
    drawThings(canvas);
    const float left = static_cast<float>(Middle) - _camera.x;
    const float top  = SubY - _camera.y;
    for (const auto& item : _bubbles.items()) {
        if (item.alive()) {
            drawDot(canvas, item.x + left, item.y + top, std::max(0.8F, item.currentRadius()), item.color);
        }
    }
    // Blinks while nothing can bite it.
    if (!_rules.hurt() || static_cast<int>(_time * 10.0F) % 2 == 0) {
        drawSubmarine(canvas, _rules.place().x + left, _rules.place().y + top, _left, _time * 18.0F);
    }
    drawTop(canvas);
}

void DiveGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Left = 24;
    constexpr int Top  = 20;
    gfx::fillSmoothRoundRect(canvas, Left, Top, 192, 140, 26, Abyss);
    // A light in the dark, then the sonar tells what it is.
    const float time = std::fmod(seconds, 3.4F);
    const float x    = 72.0F;
    const float y    = 92.0F;
    const auto shown = [time](float away) {
        const float late = time - 0.5F - away / 130.0F;
        return late < 0.0F ? 0.0F : std::max(0.0F, 1.0F - late / 1.9F);
    };
    if (time > 0.5F && time < 1.6F) {
        const float radius = (time - 0.5F) * 130.0F;
        for (int dot = 0; dot < 48; ++dot) {
            const float angle = 6.2831853F * static_cast<float>(dot) / 48.0F;
            const float at_x  = x + std::cos(angle) * radius;
            const float at_y  = y + std::sin(angle) * radius;
            if (at_x > Left + 8 && at_x < Left + 184 && at_y > Top + 8 && at_y < Top + 132) {
                drawDot(canvas, at_x, at_y, 1.7F, faded(Wave, 1.0F - radius / 170.0F));
            }
        }
    }
    drawDot(canvas, x, y, 30.0F, Water);
    drawSubmarine(canvas, x, y, false, seconds * 18.0F);
    for (int dot = 0; dot < 22; ++dot) {
        const float at_x = static_cast<float>(Left) + 16.0F + static_cast<float>(dot) * 7.6F;
        const float bend = std::sin(static_cast<float>(dot) * 0.55F) * 7.0F;
        for (const float at_y : {42.0F + bend, 140.0F + bend}) {
            const float part = shown(std::hypot(at_x - x, at_y - y));
            if (part > LeastShown) {
                drawDot(canvas, at_x, at_y, 1.6F + 1.6F * part, faded(Wall, part));
            }
        }
    }
    const float part = shown(104.0F);
    if (part > LeastShown) {
        drawFish(canvas, 178.0F, 98.0F, true, part);
    }
    drawDot(canvas, 170.0F, 84.0F, 3.0F, faded(Gold, 0.8F));
}

}  // namespace deep_dive
