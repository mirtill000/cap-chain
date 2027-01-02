/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "approach_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/flight/flight_view.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize  = 240;
constexpr int Middle      = ScreenSize / 2;
constexpr int PanelTop    = 194;
constexpr float Radians   = 3.14159265F / 180.0F;
constexpr float EyeHeight = 2.2F;
// The view looks a little down: the ground matters more than the sky.
constexpr float LookDown = 7.0F;
// Too high or too low from here, in degrees.
constexpr float GlideError = 0.8F;

constexpr std::uint32_t Runway   = 0x8E9BA8;
constexpr std::uint32_t White    = 0xFFFFFF;
constexpr std::uint32_t Mark     = 0xF6C453;
constexpr std::uint32_t Good     = 0x7CC7A0;
constexpr std::uint32_t Danger   = 0xE9697B;
constexpr std::uint32_t Water    = 0x9CCFE6;
constexpr std::uint32_t Off      = 0xD9E6EF;
constexpr std::uint32_t Building = 0xF2A66B;

const lgfx::LVGLFont TinyFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

// Large ones, to feel the speed from high up.
struct Field {
    float x;
    float y;
    float width;
    float length;
    std::uint32_t color;
};
constexpr std::array<Field, 13> Fields = {{
    {-420, 260, 260, 180, 0xD9E6A2},
    {330, 330, 240, 200, 0xF3E3A8},
    {-300, -20, 180, 150, 0xF3E3A8},
    {260, -60, 220, 170, 0xA9D79C},
    {-190, -290, 170, 170, 0xA9D79C},
    {180, -340, 160, 190, 0xD9E6A2},
    {-330, -560, 230, 200, 0xD9E6A2},
    {150, -650, 180, 150, 0xF3E3A8},
    {-120, -820, 150, 160, 0xF3E3A8},
    {280, -900, 230, 210, 0xA9D79C},
    {-300, -1080, 220, 190, 0xA9D79C},
    {130, -1160, 190, 150, 0xD9E6A2},
    {-60, -1330, 200, 110, 0xF3E3A8},
}};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

bool nearRunway(float x, float y)
{
    return std::abs(x) < 45.0F && y > -110.0F && y < final_approach::RunwayLength + 60.0F;
}

void drawFlat(lgfx::LGFX_Sprite& canvas, const flight::Camera& camera, float x, float y, float width, float length,
              std::uint32_t color)
{
    const float half                         = width / 2.0F;
    const std::array<flight::Point, 4> shape = {
        {{x - half, y, 0}, {x + half, y, 0}, {x + half, y + length, 0}, {x - half, y + length, 0}}};
    flight::drawShape(canvas, camera, shape.data(), shape.size(), color);
}

}  // namespace

namespace final_approach {

void ApproachGame::start()
{
    _time         = 0.0F;
    _engine_pause = 0.0F;
    _alarm_pause  = 0.0F;
    _called       = 1000;
    _rules.start(beginFlight(GetHAL().randomU32()));
}

void ApproachGame::step(const motion_game::Controls& controls)
{
    using audio::EffectShape;
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _engine_pause = std::max(0.0F, _engine_pause - Seconds);
    _alarm_pause  = std::max(0.0F, _alarm_pause - Seconds);

    Input input;
    input.roll        = controls.motion.tiltX();
    input.noseUp      = controls.noseUp();
    input.powerChange = (controls.next ? 1 : 0) - (controls.previous ? 1 : 0);
    input.moveFlaps   = controls.okTapped;
    const int power   = _rules.power();
    const bool flaps  = _rules.flaps();
    const auto events = _rules.step(input, Seconds);
    if (_rules.phase() != Phase::Over) {
        follow({_rules.plane().x, _rules.plane().y, _rules.plane().height, _rules.plane().bank, _rules.score()});
    }
    if (_rules.power() != power) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
    } else if (input.powerChange != 0 && _rules.phase() == Phase::Flying) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
    if (_rules.flaps() != flaps) {
        audio::play_effect({EffectShape::Triangle, 220.0F, flaps ? 180.0F : 280.0F, 0.35F, 0.2F, 0.0F});
    }
    if ((events & Touchdown) != 0) {
        audio::play_effect({EffectShape::Noise, 3200.0F, 1800.0F, 0.18F, 0.4F, 0.0F});
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.12F, 0.3F, 0.4F});
        audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.25F, 0.3F, 0.54F});
    }
    if ((events & Crash) != 0) {
        audio::play_effect({EffectShape::Noise, 1100.0F, 130.0F, 0.7F, 0.5F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 200.0F, 60.0F, 0.5F, 0.35F, 0.0F});
    }
    if (_rules.phase() != Phase::Flying) {
        return;
    }
    const auto& plane = _rules.plane();
    if (_engine_pause <= 0.0F) {
        _engine_pause    = 0.11F;
        const float tone = 66.0F + 11.0F * static_cast<float>(_rules.power());
        audio::play_effect({EffectShape::Triangle, tone, tone, 0.14F, 0.16F, 0.0F});
    }
    if (plane.speed < _rules.stallSpeed() * 1.15F && _alarm_pause <= 0.0F) {
        _alarm_pause = 0.3F;
        audio::play_effect({EffectShape::Square, 740.0F, 740.0F, 0.12F, 0.16F, 0.0F});
    }
    // The last metres can be heard.
    for (const int height : {20, 10, 5}) {
        if (plane.height <= static_cast<float>(height) && _called > height) {
            _called = height;
            audio::play_effect({EffectShape::Sine, height == 5 ? 880.0F : (height == 10 ? 740.0F : 622.0F),
                                height == 5 ? 880.0F : (height == 10 ? 740.0F : 622.0F), 0.09F, 0.25F, 0.0F});
        }
    }
}

std::string ApproachGame::scoreText(int score) const
{
    const char* mark = score >= 90 ? "A" : (score >= 75 ? "B" : (score >= 55 ? "C" : (score > 0 ? "D" : "E")));
    return std::to_string(score) + "  " + mark;
}

std::string ApproachGame::summary() const
{
    switch (_rules.outcome()) {
        case Outcome::Landed:
            return _rules.sink() < 1.0F ? "Like a feather" : (_rules.sink() < 2.0F ? "Good landing" : "A bit hard");
        case Outcome::TooHard:
            return "Too hard";
        case Outcome::WingDown:
            return "Wings not level";
        case Outcome::OffRunway:
            return "Off the runway";
        default:
            return "Runway missed";
    }
}

/* --------------------------------- Drawing -------------------------------- */

void ApproachGame::drawAirport(lgfx::LGFX_Sprite& canvas) const
{
    drawFlat(canvas, _camera, 0.0F, 0.0F, RunwayWidth + 3.0F, RunwayLength, White);
    drawFlat(canvas, _camera, 0.0F, 1.5F, RunwayWidth, RunwayLength - 3.0F, Runway);
    for (int bar = -3; bar <= 3; ++bar) {
        if (bar != 0) {
            drawFlat(canvas, _camera, static_cast<float>(bar) * 4.2F, 8.0F, 2.2F, 26.0F, White);
        }
    }
    for (float y = 52.0F; y < RunwayLength - 20.0F; y += 44.0F) {
        drawFlat(canvas, _camera, 0.0F, y, 1.4F, 22.0F, White);
    }
    // Here.
    for (const float side : {-1.0F, 1.0F}) {
        drawFlat(canvas, _camera, side * 8.0F, AimY - 14.0F, 5.0F, 40.0F, Mark);
    }

    // Two white and two red: on the right way down.
    if (_rules.plane().y < AimY) {
        const float glide = _rules.glide();
        for (int lamp = 0; lamp < 4; ++lamp) {
            const auto seen =
                _camera.project({-RunwayWidth / 2.0F - 24.0F + 6.0F * static_cast<float>(lamp), AimY, 1.0F});
            if (!seen.visible || seen.position.x < -20.0F || seen.position.x > 260.0F || seen.position.y < -20.0F ||
                seen.position.y > 260.0F) {
                continue;
            }
            const bool high  = glide > GlideDegrees + (static_cast<float>(3 - lamp) - 1.5F) * 0.5F;
            const int radius = std::clamp(rounded(seen.scale * 1.6F), 2, 9);
            gfx::fillSmoothCircle(canvas, rounded(seen.position.x), rounded(seen.position.y), radius,
                                  high ? White : Danger);
        }
    }

    // The tower.
    const auto foot = _camera.project({58.0F, 200.0F, 0.0F});
    const auto top  = _camera.project({58.0F, 200.0F, 20.0F});
    if (foot.visible && top.visible && foot.scale < 6.0F && std::abs(top.position.x) < 500.0F) {
        gfx::drawWideLine(canvas, rounded(foot.position.x), rounded(foot.position.y), rounded(top.position.x),
                          rounded(top.position.y), std::max(1.0F, foot.scale * 2.5F), White);
        gfx::fillSmoothCircle(canvas, rounded(top.position.x), rounded(top.position.y),
                              std::max(1, rounded(foot.scale * 5.0F)), Building);
    }
}

void ApproachGame::drawAim(lgfx::LGFX_Sprite& canvas) const
{
    // Far ahead, on the way through the moving air.
    const auto& plane = _rules.plane();
    const float ahead = plane.speed * std::cos(plane.pitch * Radians);
    const float east  = ahead * std::sin(plane.heading * Radians) + _rules.air().x;
    const float north = ahead * std::cos(plane.heading * Radians) + _rules.air().y;
    const auto seen   = _camera.project(
        {plane.x + east * 20.0F, plane.y + north * 20.0F, plane.height + EyeHeight + plane.climb * 20.0F});
    if (!seen.visible) {
        return;
    }
    const int x = std::clamp(rounded(seen.position.x), 16, ScreenSize - 16);
    const int y = std::clamp(rounded(seen.position.y), 46, PanelTop - 14);
    gfx::fillArc(canvas, x, y, 9, 7, 0.0F, 360.0F, Theme.text);
    gfx::drawWideLine(canvas, x - 17, y, x - 9, y, 1.2F, Theme.text);
    gfx::drawWideLine(canvas, x + 9, y, x + 17, y, 1.2F, Theme.text);
}

void ApproachGame::drawBeacon(lgfx::LGFX_Sprite& canvas) const
{
    // The runway is small from far away.
    const auto seen = _camera.project({0.0F, AimY, 0.0F});
    if (!seen.visible || seen.scale > 0.4F || seen.position.x < 12.0F || seen.position.x > 228.0F) {
        return;
    }
    const int x = rounded(seen.position.x);
    const int y = rounded(seen.position.y - 24.0F + 3.0F * std::sin(_time * 4.0F));
    canvas.fillTriangle(x - 10, y - 9, x + 10, y - 9, x, y + 5, Theme.text);
    canvas.fillTriangle(x - 6, y - 7, x + 6, y - 7, x, y + 1, Mark);
}

void ApproachGame::drawGlide(lgfx::LGFX_Sprite& canvas) const
{
    // Not while it levels off to land.
    if (_rules.plane().y > AimY - 200.0F) {
        return;
    }
    const float error = _rules.glide() - GlideDegrees;
    const bool good   = std::abs(error) <= GlideError;
    const auto color  = good ? Good : Danger;
    gfx::fillSmoothRoundRect(canvas, 148, 8, 84, 28, 14, color);
    write(canvas, good ? "On path" : (error > 0.0F ? "High" : "Low"), 190, 22, SmallFont, good ? Theme.text : White,
          color);
}

void ApproachGame::drawWind(lgfx::LGFX_Sprite& canvas) const
{
    // Seen from above, with the plane that goes up.
    const auto& air      = _rules.air();
    const float strength = std::hypot(air.x, air.y);
    const float way      = std::atan2(air.x, air.y) / Radians - _rules.plane().heading;
    gfx::fillSmoothRoundRect(canvas, 8, 8, 94, 28, 14, Theme.surface);
    const auto tip   = motion_game::around(way, 9.0F, 25, 22);
    const auto tail  = motion_game::around(way, -9.0F, 25, 22);
    const auto left  = motion_game::around(way - 145.0F, 9.0F, tip.x, tip.y);
    const auto right = motion_game::around(way + 145.0F, 9.0F, tip.x, tip.y);
    gfx::drawWideLine(canvas, tail.x, tail.y, tip.x, tip.y, 1.4F, Theme.accent);
    gfx::drawWideLine(canvas, left.x, left.y, tip.x, tip.y, 1.4F, Theme.accent);
    gfx::drawWideLine(canvas, right.x, right.y, tip.x, tip.y, 1.4F, Theme.accent);
    write(canvas, ("Wind " + std::to_string(rounded(strength))).c_str(), 66, 22, SmallFont, Theme.text, Theme.surface);
}

void ApproachGame::drawInstruments(lgfx::LGFX_Sprite& canvas) const
{
    const auto& plane = _rules.plane();
    gfx::fillSmoothRoundRect(canvas, -20, PanelTop, ScreenSize + 40, 80, 18, Theme.surface);
    constexpr int ValueY = PanelTop + 15;
    constexpr int NameY  = PanelTop + 34;
    const bool slow      = plane.speed < _rules.stallSpeed() * 1.15F && _rules.phase() == Phase::Flying;
    write(canvas, std::to_string(rounded(plane.speed)).c_str(), 33, ValueY, HeaderFont, slow ? Danger : Theme.text,
          Theme.surface);
    write(canvas, slow ? "Slow!" : "Speed", 33, NameY, TinyFont, slow ? Danger : Theme.secondary, Theme.surface);
    write(canvas, std::to_string(std::max(0, rounded(plane.height))).c_str(), 91, ValueY, HeaderFont, Theme.text,
          Theme.surface);
    write(canvas, "Height", 91, NameY, TinyFont, Theme.secondary, Theme.surface);
    for (int bar = 0; bar < PowerLevels; ++bar) {
        const int height = 6 + bar * 3;
        gfx::fillSmoothRoundRect(canvas, 131 + bar * 8, ValueY + 8 - height, 6, height, 2,
                                 bar < _rules.power() ? Theme.accent : Off);
    }
    write(canvas, "Power", 150, NameY, TinyFont, Theme.secondary, Theme.surface);
    const bool flaps = _rules.flaps();
    gfx::fillSmoothRoundRect(canvas, 188, ValueY - 10, 38, 20, 10, flaps ? Good : Off);
    gfx::fillSmoothCircle(canvas, flaps ? 216 : 198, ValueY, 7, White);
    write(canvas, "Flaps", 207, NameY, TinyFont, Theme.secondary, Theme.surface);
}

void ApproachGame::draw(lgfx::LGFX_Sprite& canvas)
{
    const auto& plane = _rules.plane();
    const float shake = _rules.phase() == Phase::Crashed ? std::sin(_time * 60.0F) * 0.5F : 0.0F;
    _camera.place({plane.x, plane.y, plane.height + EyeHeight + shake}, plane.heading, plane.pitch - LookDown,
                  plane.bank);
    flight::drawLandscape(canvas, _camera, {});
    for (const auto& field : Fields) {
        drawFlat(canvas, _camera, field.x, field.y, field.width, field.length, field.color);
    }
    // A river before the runway.
    drawFlat(canvas, _camera, 0.0F, -505.0F, 1800.0F, 40.0F, Water);
    for (const auto& cloud : {flight::Point{-500, 900, 210}, {350, 1200, 260}, {900, 800, 230}, {-1100, 1000, 280}}) {
        flight::drawCloud(canvas, _camera, cloud, 55.0F, White);
    }
    drawAirport(canvas);
    flight::drawCountry(canvas, _camera, plane.x, plane.y, nearRunway);
    if (const auto then = ghost()) {
        drawGhost(canvas, _camera.project({then->x, then->y, then->height + 1.0F}), then->angle - plane.bank, 11.0F);
    }
    if (_rules.phase() == Phase::Flying) {
        drawBeacon(canvas);
        drawAim(canvas);
        drawGlide(canvas);
    }
    drawWind(canvas);
    drawInstruments(canvas);
    if (_rules.phase() == Phase::Crashed) {
        gfx::fillSmoothRoundRect(canvas, Middle - 84, 92, 168, 40, 20, Danger);
        write(canvas, summary().c_str(), Middle, 112, HeaderFont, White, Danger);
    }
}

void ApproachGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    // The runway leans the other way.
    constexpr int Y  = 74;
    const float lean = 16.0F * std::sin(seconds * 1.6F);
    motion_game::drawDevice(canvas, Middle, Y, lean, Theme.text, 0xBFE3B4);
    const auto low_left   = motion_game::around(180.0F + 38.0F, 40.0F, Middle, Y);
    const auto low_right  = motion_game::around(180.0F - 38.0F, 40.0F, Middle, Y);
    const auto high_left  = motion_game::around(-16.0F, 16.0F, Middle, Y);
    const auto high_right = motion_game::around(16.0F, 16.0F, Middle, Y);
    canvas.fillTriangle(low_left.x, low_left.y, low_right.x, low_right.y, high_right.x, high_right.y, Runway);
    canvas.fillTriangle(low_left.x, low_left.y, high_left.x, high_left.y, high_right.x, high_right.y, Runway);
    gfx::drawWideLine(canvas, Middle, Y - 10, Middle, Y - 4, 1.0F, White);
    gfx::drawWideLine(canvas, Middle, Y + 6, Middle, Y + 20, 2.0F, White);
}

}  // namespace final_approach
