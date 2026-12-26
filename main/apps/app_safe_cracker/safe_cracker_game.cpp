/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "safe_cracker_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/rotated_picture/rotated_picture.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <hal/hal.h>
#include <optional>

namespace {

constexpr int ScreenSize   = 240;
constexpr int Middle       = ScreenSize / 2;
constexpr int CenterSize   = 80;
constexpr int DoorRadius   = 119;
constexpr int RimOuter     = 115;
constexpr int RimInner     = 104;
constexpr int DialRadius   = 100;
constexpr int NumberRadius = 75;
constexpr int KnobRadius   = 58;
constexpr int LabelWidth   = 28;
constexpr int LabelHeight  = 20;
constexpr float Radians    = 3.14159265F / 180.0F;
// Each side of the lowest point of the rim.
constexpr float LargestAlarmArc = 125.0F;
constexpr float SirenSeconds    = 0.22F;
constexpr float WrongSeconds    = 0.35F;
constexpr int LastSeconds       = 10;

constexpr std::uint32_t AlertColor = 0xE8776B;
constexpr std::uint32_t GoldColor  = 0xF6C453;
constexpr std::uint32_t White      = 0xFFFFFF;

struct DoorColors {
    std::uint32_t door;
    std::uint32_t rim;
};
// One for each safe, in turn.
constexpr std::array<DoorColors, 4> Doors = {{
    {0x9FD3CB, 0x83BFB6},
    {0xB4C3EC, 0x99ABDD},
    {0xEFC3B2, 0xE0AA95},
    {0xD3BBE6, 0xBEA1D6},
}};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont NumberFont{&font_noto_sans_semibold_32};

const DoorColors& doorColors(int safe)
{
    return Doors[static_cast<std::size_t>(safe - 1) % Doors.size()];
}

std::unique_ptr<lgfx::LGFX_Sprite> createSprite(int width, int height)
{
    auto sprite = std::make_unique<lgfx::LGFX_Sprite>(&GetHAL().gfxCanvas());
    sprite->setColorDepth(GetHAL().gfxCanvas().getColorDepth());
    sprite->setPsram(true);
    if (sprite->createSprite(width, height) == nullptr) {
        return nullptr;
    }
    return sprite;
}

rotated_picture::Picture pictureOf(lgfx::LGFX_Sprite& sprite)
{
    return {static_cast<std::uint16_t*>(sprite.getBuffer()), sprite.width(), sprite.height(),
            (sprite.getColorDepth() & lgfx::color_depth_t::nonswapped) == 0};
}

struct Point {
    int x;
    int y;
};

// Degrees clockwise from the top of the screen.
Point around(float degrees, float radius, int x = Middle, int y = Middle)
{
    return {x + static_cast<int>(std::lround(std::sin(degrees * Radians) * radius)),
            y - static_cast<int>(std::lround(std::cos(degrees * Radians) * radius))};
}

void write(lgfx::LGFX_Sprite& canvas, const char* text, int x, int y, const lgfx::LVGLFont& font, std::uint32_t color,
           std::uint32_t background, lgfx::textdatum_t datum = lgfx::textdatum_t::middle_center)
{
    canvas.setFont(&font);
    canvas.setTextDatum(datum);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text, x, y);
}

void drawChevron(lgfx::LGFX_Sprite& canvas, int x, int y, int direction, std::uint32_t color)
{
    canvas.drawWideLine(x - direction * 3, y - 7, x + direction * 3, y, 1.8F, color);
    canvas.drawWideLine(x + direction * 3, y, x - direction * 3, y + 7, 1.8F, color);
}

void drawMark(lgfx::LGFX_Sprite& canvas, float degrees, float outer, float inner, float half, int x, int y,
              std::uint32_t color)
{
    const Point left  = around(degrees - half, outer, x, y);
    const Point right = around(degrees + half, outer, x, y);
    const Point tip   = around(degrees, inner, x, y);
    canvas.fillTriangle(left.x, left.y, right.x, right.y, tip.x, tip.y, color);
}

}  // namespace

namespace safe_cracker {

SafeCrackerGame::SafeCrackerGame()
    : _door(createSprite(ScreenSize, ScreenSize)),
      _center(createSprite(CenterSize, CenterSize)),
      _label(createSprite(LabelWidth, LabelHeight))
{
}

SafeCrackerGame::~SafeCrackerGame() = default;

void SafeCrackerGame::start()
{
    _angle       = 0.0F;
    _time        = 0.0F;
    _siren_after = 0.0F;
    _wrong_left  = 0.0F;
    _last_second = LastSeconds + 1;
    _caught      = false;
    _coins.clear();
    _rules.start(GetHAL().randomU32(), 0.0F);
}

void SafeCrackerGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _angle                  = controls.motion.angle();
    _time += Seconds;
    _wrong_left = std::max(0.0F, _wrong_left - Seconds);
    _coins.step(Seconds, 260.0F, 0.6F);
    if (controls.ok) {
        _pressed_angle = _angle;
    }
    const auto tried  = controls.okTapped ? std::optional<float>(_pressed_angle) : std::nullopt;
    const auto events = _rules.step(_angle, controls.motion.turnRate(), tried, Seconds);
    if ((events & Wrong) != 0) {
        _wrong_left = WrongSeconds;
    }
    if ((events & Caught) != 0) {
        _caught = true;
    }
    if ((events & Opened) != 0) {
        _coins.burst(Middle, Middle, 40, 210.0F, 1.3F, 8.0F, GoldColor, GetHAL().randomU32());
    }
    playSounds(events);
}

void SafeCrackerGame::playSounds(std::uint8_t events)
{
    using audio::EffectShape;
    if ((events & Tick) != 0) {
        if (_rules.phase() == Phase::Dialing) {
            const float closeness = _rules.closeness();
            // A dull click in the wrong direction or far away, then higher and higher.
            const float tone = closeness > 0.0F ? 500.0F + 1700.0F * closeness * closeness : 260.0F;
            audio::play_effect({EffectShape::Triangle, tone, tone * 0.7F, 0.03F, 0.25F + 0.2F * closeness, 0.0F});
            if (_rules.onNumber()) {
                audio::play_effect({EffectShape::Sine, 2900.0F, 2700.0F, 0.07F, 0.3F, 0.03F});
            }
        } else {
            audio::play_effect({EffectShape::Triangle, 260.0F, 180.0F, 0.025F, 0.2F, 0.0F});
        }
    }
    if ((events & Found) != 0) {
        audio::play_effect({EffectShape::Square, 190.0F, 90.0F, 0.09F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 784.0F, 1175.0F, 0.13F, 0.3F, 0.06F});
    }
    if ((events & Opened) != 0) {
        audio::play_effect({EffectShape::Noise, 500.0F, 2500.0F, 0.5F, 0.2F, 0.15F});
        audio::play_effect({EffectShape::Triangle, 1047.0F, 1047.0F, 0.12F, 0.3F, 0.25F});
        audio::play_effect({EffectShape::Triangle, 1568.0F, 1568.0F, 0.25F, 0.3F, 0.38F});
    }
    if ((events & Wrong) != 0) {
        audio::play_effect({EffectShape::Square, 160.0F, 110.0F, 0.2F, 0.3F, 0.0F});
    }
    if ((events & NewSafe) != 0) {
        audio::play_effect({EffectShape::Triangle, 440.0F, 660.0F, 0.12F, 0.25F, 0.0F});
    }
    if ((events & Caught) != 0) {
        audio::play_effect({EffectShape::Square, 880.0F, 440.0F, 0.6F, 0.35F, 0.0F});
    }

    _siren_after -= motion_game::StepSeconds;
    if (_rules.tooFast() && _siren_after <= 0.0F) {
        _siren_after = SirenSeconds;
        audio::play_effect({EffectShape::Square, 620.0F, 760.0F, 0.1F, 0.15F, 0.0F});
    }
    const int second = static_cast<int>(std::ceil(_rules.secondsLeft()));
    if (second < _last_second) {
        _last_second = second;
        if (second > 0) {
            audio::play_effect({EffectShape::Sine, 1320.0F, 1320.0F, 0.05F, 0.2F, 0.0F});
        }
    }
}

std::string SafeCrackerGame::summary() const
{
    const int opened = _rules.opened();
    return (_caught ? "Caught, " : "Time is up, ") + std::to_string(opened) + (opened == 1 ? " safe" : " safes");
}

/* --------------------------------- Drawing -------------------------------- */

void SafeCrackerGame::drawDoor(lgfx::LGFX_Sprite& canvas, int safe)
{
    const auto& colors = doorColors(safe);
    canvas.fillScreen(Theme.background);
    canvas.fillSmoothCircle(Middle, Middle, DoorRadius, colors.door);
    canvas.fillSmoothCircle(Middle, Middle, RimOuter, colors.rim);
    canvas.fillSmoothCircle(Middle, Middle, RimInner, colors.door);
    canvas.fillSmoothCircle(Middle, Middle, DialRadius, Theme.surface);
    for (int number = 0; number < DialNumbers; ++number) {
        const float degrees = static_cast<float>(number) * DegreesPerNumber;
        const bool major    = number % 5 == 0;
        const Point from    = around(degrees, 95.0F);
        const Point to      = around(degrees, major ? 87.0F : 91.0F);
        canvas.drawWideLine(from.x, from.y, to.x, to.y, major ? 1.6F : 0.8F, major ? Theme.text : Theme.secondary);
    }
    if (_label != nullptr) {
        auto& label = *_label;
        for (int number = 0; number < DialNumbers; number += 10) {
            const float degrees = static_cast<float>(number) * DegreesPerNumber;
            const Point place   = around(degrees, NumberRadius);
            label.fillScreen(Theme.surface);
            write(label, std::to_string(number).c_str(), LabelWidth / 2, LabelHeight / 2, SmallFont, Theme.text,
                  Theme.surface);
            rotated_picture::draw(pictureOf(label), pictureOf(canvas), static_cast<float>(place.x),
                                  static_cast<float>(place.y), degrees);
        }
    }
    canvas.fillSmoothCircle(Middle, Middle, KnobRadius, colors.door);
}

// All that keeps its place in the room while the device turns.
void SafeCrackerGame::drawRim(lgfx::LGFX_Sprite& canvas) const
{
    // Angles of fillArc start from the right side.
    const float bottom = 90.0F - _angle;
    const float arc    = _rules.alarm() * LargestAlarmArc;
    if (arc > 0.5F) {
        const bool lit = !_rules.tooFast() || std::fmod(_time, 0.2F) < 0.12F;
        canvas.fillArc(Middle, Middle, RimOuter - 2, RimInner + 2, bottom - arc, bottom + arc,
                       lit ? AlertColor : GoldColor);
    }
    const auto phase = _rules.phase();
    if (phase == Phase::Dialing || phase == Phase::TurningBack) {
        // Dots that run in the direction to turn.
        const float run = std::fmod(_time * 1.6F, 1.0F);
        for (int index = 0; index < 4; ++index) {
            const float place = (static_cast<float>(index) + run) / 4.0F;
            const Point dot =
                around(-_angle + static_cast<float>(_rules.direction()) * (12.0F + place * 38.0F), 109.5F);
            canvas.fillSmoothCircle(dot.x, dot.y, 1 + static_cast<int>(std::lround(3.0F * std::sin(place * 3.14F))),
                                    White);
        }
    }
    drawMark(canvas, -_angle, 114.0F, 93.0F, 6.0F, Middle, Middle, Theme.text);
}

void SafeCrackerGame::drawCenter(lgfx::LGFX_Sprite& canvas)
{
    const auto phase          = _rules.phase();
    std::uint32_t background  = doorColors(_rules.safe()).door;
    const std::uint32_t light = doorColors(_rules.safe()).rim;
    constexpr int Half        = CenterSize / 2;
    canvas.fillScreen(background);
    if (phase == Phase::Opening) {
        write(canvas, "Open!", Half, 24, HeaderFont, Theme.text, background);
        write(canvas, ("+" + std::to_string(_rules.reward())).c_str(), Half, 52, HeaderFont, Theme.text, background);
        return;
    }
    if (phase == Phase::TurningBack) {
        write(canvas, "Turn", Half, 28, HeaderFont, Theme.text, background);
        write(canvas, "back", Half, 50, HeaderFont, Theme.text, background);
        return;
    }
    for (int index = 0; index < NumbersPerSafe; ++index) {
        canvas.fillSmoothCircle(Half + (index - 1) * 18, 8, 6, index < _rules.found() ? GoldColor : light);
    }
    const bool wrong  = _wrong_left > 0.0F;
    const auto number = std::to_string(Rules::numberAt(_angle));
    const int shake   = wrong ? static_cast<int>(std::lround(std::sin(_wrong_left * 60.0F) * 4.0F)) : 0;
    write(canvas, number.c_str(), Half + shake, 38, NumberFont, wrong ? AlertColor : Theme.text, background);
    const int direction = _rules.direction();
    drawChevron(canvas, Half + direction * 33, 38, direction, White);

    // The same as the sound of the last click, for those who play without it.
    constexpr int Bars = 5;
    const float level  = _rules.closeness() * static_cast<float>(Bars);
    for (int index = 0; index < Bars; ++index) {
        const int height = 6 + index * 3;
        const bool on    = _rules.onNumber() || (level > 0.0F && level >= static_cast<float>(index) + 0.15F);
        const auto color = on ? (_rules.onNumber() ? GoldColor : White) : light;
        canvas.fillSmoothRoundRect(Half - 27 + index * 11, 78 - height, 9, height, 3, color);
    }
}

void SafeCrackerGame::draw(lgfx::LGFX_Sprite& canvas)
{
    if (_door != nullptr && _door_safe != _rules.safe()) {
        _door_safe = _rules.safe();
        drawDoor(*_door, _door_safe);
    }
    if (_door != nullptr) {
        std::memcpy(canvas.getBuffer(), _door->getBuffer(), _door->bufferLength());
    } else {
        drawDoor(canvas, _rules.safe());
    }
    drawRim(canvas);
    if (_rules.onNumber() && _rules.phase() == Phase::Dialing) {
        canvas.fillArc(Middle, Middle, KnobRadius, KnobRadius - 4, 0.0F, 360.0F, GoldColor);
    }
    if (_center != nullptr) {
        drawCenter(*_center);
        rotated_picture::draw(pictureOf(*_center), pictureOf(canvas), static_cast<float>(Middle),
                              static_cast<float>(Middle), -_angle);
    }
    for (const auto& coin : _coins.items()) {
        if (coin.alive()) {
            canvas.fillSmoothCircle(static_cast<int>(coin.x), static_cast<int>(coin.y),
                                    std::max(1, static_cast<int>(coin.currentRadius())), coin.color);
        }
    }

    const int seconds = static_cast<int>(std::ceil(_rules.secondsLeft()));
    write(canvas, std::to_string(seconds).c_str(), 8, 15, SmallFont, seconds <= LastSeconds ? AlertColor : Theme.text,
          Theme.background, lgfx::textdatum_t::middle_left);
    write(canvas, std::to_string(_rules.score()).c_str(), ScreenSize - 8, 15, SmallFont, Theme.text, Theme.background,
          lgfx::textdatum_t::middle_right);
}

void SafeCrackerGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    // The device turns, the mark stays.
    const float angle     = std::sin(seconds * 1.7F) * 50.0F;
    constexpr int Y       = 94;
    constexpr int Side    = 40;
    constexpr int Corner  = 18;
    constexpr float Reach = 56.57F;
    const auto body       = [&](float radius, std::uint32_t color) {
        std::array<Point, 4> corners{};
        for (std::size_t index = 0; index < corners.size(); ++index) {
            corners[index] = around(angle + 45.0F + 90.0F * static_cast<float>(index), Reach, Middle, Y);
        }
        for (std::size_t index = 0; index < corners.size(); ++index) {
            const Point next = corners[(index + 1) % corners.size()];
            canvas.drawWideLine(corners[index].x, corners[index].y, next.x, next.y, radius, color);
        }
        canvas.fillTriangle(corners[0].x, corners[0].y, corners[1].x, corners[1].y, corners[2].x, corners[2].y, color);
        canvas.fillTriangle(corners[0].x, corners[0].y, corners[2].x, corners[2].y, corners[3].x, corners[3].y, color);
    };
    body(static_cast<float>(Corner), Theme.text);
    body(static_cast<float>(Corner) - 5.0F, doorColors(1).door);
    canvas.fillSmoothCircle(Middle, Y, Side + 2, Theme.surface);
    for (int index = 0; index < 12; ++index) {
        const float degrees = angle + static_cast<float>(index) * 30.0F;
        const Point from    = around(degrees, 38.0F, Middle, Y);
        const Point to      = around(degrees, index % 3 == 0 ? 29.0F : 33.0F, Middle, Y);
        canvas.drawWideLine(from.x, from.y, to.x, to.y, 1.4F, index == 0 ? AlertColor : Theme.text);
    }
    canvas.fillSmoothCircle(Middle, Y, 20, doorColors(1).rim);
    drawMark(canvas, 0.0F, 50.0F, 34.0F, 9.0F, Middle, Y, Theme.text);
}

}  // namespace safe_cracker
