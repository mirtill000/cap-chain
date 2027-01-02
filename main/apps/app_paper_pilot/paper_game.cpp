/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "paper_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr float PixelsMetre = 4.0F;
constexpr float PlaneX      = 17.0F;
constexpr float Radians     = 3.14159265F / 180.0F;
constexpr int PostEvery     = 100;

constexpr std::uint32_t Sky      = 0xFCEBD9;
constexpr std::uint32_t Sun      = 0xFBD98B;
constexpr std::uint32_t FarHill  = 0xF6D3BC;
constexpr std::uint32_t NearHill = 0xEDBFA6;
constexpr std::uint32_t Grass    = 0xB9D69B;
constexpr std::uint32_t Edge     = 0x8FBB77;
constexpr std::uint32_t Leaves   = 0x9CC788;
constexpr std::uint32_t Trunk    = 0xB08968;
constexpr std::uint32_t UpAir    = 0xFFF8E3;
constexpr std::uint32_t UpArrow  = 0xF2B45E;
constexpr std::uint32_t DownAir  = 0xDCDDE6;
constexpr std::uint32_t DownMark = 0x8F9BBB;
constexpr std::uint32_t White    = 0xFFFFFF;
constexpr std::uint32_t Danger   = 0xD9485A;
// As if the sky were seen through it.
constexpr std::uint32_t GhostSheet = 0xFCF3E8;
constexpr std::uint32_t GhostShade = 0xF5D2BC;
constexpr std::uint32_t GhostEdge  = 0xCBA994;

const lgfx::LVGLFont TinyFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

// A folded sheet that goes to the right.
void drawPlane(lgfx::LGFX_Sprite& canvas, int x, int y, float pitch, float size, std::uint32_t sheet = White,
               std::uint32_t shade = paper_pilot::Theme.accent, std::uint32_t edge = paper_pilot::Theme.text)
{
    const float sine   = std::sin(pitch * Radians) * size;
    const float cosine = std::cos(pitch * Radians) * size;
    const auto at      = [&](float ahead, float up) -> motion_game::Point {
        return {x + rounded(ahead * cosine - up * sine), y - rounded(ahead * sine + up * cosine)};
    };
    const auto nose = at(17.0F, 0.0F);
    const auto wing = at(-15.0F, 8.0F);
    const auto fold = at(-9.0F, 0.0F);
    const auto keel = at(-12.0F, -8.0F);
    canvas.fillTriangle(nose.x, nose.y, fold.x, fold.y, keel.x, keel.y, shade);
    canvas.fillTriangle(nose.x, nose.y, wing.x, wing.y, fold.x, fold.y, sheet);
    const auto line = [&](const motion_game::Point& from, const motion_game::Point& to) {
        gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, 1.3F * size, edge);
    };
    line(nose, wing);
    line(wing, fold);
    line(fold, keel);
    line(keel, nose);
    line(nose, fold);
}

}  // namespace

namespace paper_pilot {

int PaperGame::screenX(float x) const
{
    return rounded((x - _view_x) * PixelsMetre);
}

int PaperGame::screenY(float height) const
{
    return ScreenSize - rounded((height - _view_y) * PixelsMetre);
}

void PaperGame::start()
{
    _time        = 0.0F;
    _view_x      = -PlaneX;
    _trail_pause = 0.0F;
    _wind_pause  = 0.0F;
    _trail.clear();
    _rules.start(beginFlight(GetHAL().randomU32()));
    _view_y = std::max(0.0F, _rules.height() - 36.0F);
}

void PaperGame::step(const motion_game::Controls& controls)
{
    using audio::EffectShape;
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _trail_pause = std::max(0.0F, _trail_pause - Seconds);
    _wind_pause  = std::max(0.0F, _wind_pause - Seconds);

    float flick = 0.0F;
    if (controls.motion.takeFlick() != motion::Flick::None) {
        flick = controls.motion.flickStrength();
    } else if (controls.okTapped) {
        // Also without the movement.
        flick = (WeakestFlick + StrongestFlick) / 2.0F;
    }
    const auto events = _rules.step(controls.noseUp(), flick, Seconds);
    if ((events & Thrown) != 0) {
        audio::play_effect({EffectShape::Noise, 1400.0F, 4200.0F, 0.3F, 0.25F, 0.0F});
    }
    if ((events & Lifted) != 0) {
        audio::play_effect({EffectShape::Sine, 523.0F, 784.0F, 0.3F, 0.22F, 0.0F});
    }
    if ((events & Stall) != 0) {
        audio::play_effect({EffectShape::Triangle, 494.0F, 262.0F, 0.3F, 0.25F, 0.0F});
    }
    if ((events & Ground) != 0) {
        audio::play_effect({EffectShape::Noise, 1600.0F, 500.0F, 0.25F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 330.0F, 196.0F, 0.35F, 0.25F, 0.1F});
    }

    if (_rules.phase() == Phase::Flying || (events & Ground) != 0) {
        follow({_rules.x(), 0.0F, _rules.height(), _rules.plane().pitch, _rules.score()});
    }

    _view_x += (_rules.x() - PlaneX - _view_x) * std::min(1.0F, Seconds * 8.0F);
    const float goal = std::max(0.0F, _rules.height() - 36.0F);
    _view_y += (goal - _view_y) * std::min(1.0F, Seconds * 3.0F);
    _trail.step(Seconds);
    if (_rules.phase() != Phase::Flying) {
        return;
    }
    if (_trail_pause <= 0.0F) {
        _trail_pause = 0.09F;
        _trail.add({_rules.x() - 3.5F, _rules.height(), 0.0F, 0.0F, 1.1F, 1.1F, 3.0F, White});
    }
    if (_wind_pause <= 0.0F) {
        // The faster, the louder.
        _wind_pause       = 0.1F;
        const float speed = std::clamp((_rules.plane().speed - 6.0F) / 14.0F, 0.0F, 1.0F);
        audio::play_effect({EffectShape::Noise, 700.0F + 1800.0F * speed, 700.0F + 1800.0F * speed, 0.13F,
                            0.03F + 0.1F * speed, 0.0F});
    }
}

std::string PaperGame::summary() const
{
    return _rules.time() >= LongestGame ? "What a flight" : std::to_string(rounded(_rules.time())) + " s in the air";
}

/* --------------------------------- Drawing -------------------------------- */

void PaperGame::drawHills(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Sky);
    gfx::fillSmoothCircle(canvas, 186, 62, 22, Sun);
    const int low = rounded(_view_y * 0.8F);
    for (int x = 0; x < ScreenSize; ++x) {
        const float far_x  = static_cast<float>(x) + _view_x * 0.7F;
        const float near_x = static_cast<float>(x) + _view_x * 1.6F;
        const int far_y    = 158 + low + rounded(13.0F * std::sin(far_x / 47.0F) + 7.0F * std::sin(far_x / 19.0F));
        const int near_y =
            184 + low + rounded(11.0F * std::sin(near_x / 39.0F + 2.0F) + 5.0F * std::sin(near_x / 15.0F));
        if (far_y < ScreenSize) {
            canvas.drawFastVLine(x, far_y, std::max(0, std::min(near_y, ScreenSize) - far_y), FarHill);
        }
        if (near_y < ScreenSize) {
            canvas.drawFastVLine(x, near_y, ScreenSize - near_y, NearHill);
        }
    }
}

void PaperGame::drawCurrents(lgfx::LGFX_Sprite& canvas) const
{
    for (const auto& current : _rules.currents()) {
        const int left  = screenX(current.x);
        const int right = screenX(current.x + current.width);
        if (current.width <= 0.0F || right < 0 || left > ScreenSize) {
            continue;
        }
        const bool up           = current.strength > 0.0F;
        const int top           = up ? std::max(-20, screenY(HighestThermal)) : -20;
        const std::uint32_t air = up ? UpAir : DownAir;
        gfx::fillSmoothRoundRect(canvas, left, top, right - left, ScreenSize - top + 20, 18, air);
        // Arrows that move with the air, more of them where it is stronger.
        const int columns = up ? 3 : 2;
        for (int column = 0; column < columns; ++column) {
            const int x = left + (right - left) * (2 * column + 1) / (2 * columns);
            for (int row = 0; row < 5; ++row) {
                const float moved =
                    std::fmod(_time * (up ? 46.0F : 34.0F) + static_cast<float>(row * 60 + column * 23), 300.0F);
                const int y = up ? ScreenSize + 20 - rounded(moved) : -30 + rounded(moved);
                if (y < top + 14 || y > ScreenSize + 10) {
                    continue;
                }
                const int wing            = up ? 6 : -6;
                const std::uint32_t color = up ? UpArrow : DownMark;
                gfx::drawWideLine(canvas, x - 6, y + wing, x, y, 1.5F, color);
                gfx::drawWideLine(canvas, x + 6, y + wing, x, y, 1.5F, color);
            }
        }
    }
}

void PaperGame::drawGround(lgfx::LGFX_Sprite& canvas) const
{
    // Trees behind the edge, always the same.
    const int first = static_cast<int>(std::floor(_view_x / 14.0F)) - 1;
    for (int index = first; index < first + 7; ++index) {
        const auto seed = static_cast<std::uint32_t>(index) * 2654435761U;
        if ((seed >> 28U) < 6U) {
            continue;
        }
        const float place = static_cast<float>(index) * 14.0F + static_cast<float>(seed >> 24U & 7U);
        const int x       = screenX(place);
        const int y       = screenY(_rules.ground(place));
        const int height  = 14 + static_cast<int>(seed >> 20U & 7U);
        gfx::drawWideLine(canvas, x, y + 2, x, y - height, 2.0F, Trunk);
        gfx::fillSmoothCircle(canvas, x, y - height - 4, 9 + static_cast<int>(seed >> 16U & 3U), Leaves);
    }
    for (int x = 0; x < ScreenSize; ++x) {
        const int top = screenY(_rules.ground(_view_x + static_cast<float>(x) / PixelsMetre));
        if (top < ScreenSize) {
            canvas.drawFastVLine(x, top, 4, Edge);
            canvas.drawFastVLine(x, top + 4, ScreenSize - top, Grass);
        }
    }
    // A post every 100 metres.
    const int post = (static_cast<int>(std::max(0.0F, _view_x)) / PostEvery + 1) * PostEvery;
    const int x    = screenX(static_cast<float>(post));
    if (x < ScreenSize + 30) {
        const int y = screenY(_rules.ground(static_cast<float>(post)));
        gfx::drawWideLine(canvas, x, y + 3, x, y - 20, 1.8F, Theme.text);
        gfx::fillSmoothRoundRect(canvas, x - 21, y - 38, 42, 20, 7, Theme.surface);
        write(canvas, std::to_string(post).c_str(), x, y - 28, TinyFont, Theme.text, Theme.surface);
    }
}

void PaperGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawHills(canvas);
    drawCurrents(canvas);
    drawGround(canvas);
    for (const auto& item : _trail.items()) {
        if (item.alive()) {
            gfx::fillSmoothCircle(canvas, screenX(item.x), screenY(item.y), std::max(1, rounded(item.currentRadius())),
                                  item.color);
        }
    }
    if (racing()) {
        // It stays where it landed.
        const auto then = ghost().value_or(best().last());
        if (const int x = screenX(then.x); x > -20 && x < ScreenSize + 20) {
            drawPlane(canvas, x, screenY(then.height) - 3, then.angle, 1.0F, GhostSheet, GhostShade, GhostEdge);
        }
    }
    const auto& plane = _rules.plane();
    const bool ready  = _rules.phase() == Phase::Ready;
    const int bob     = ready ? rounded(std::sin(_time * 3.0F) * 3.0F) : 0;
    drawPlane(canvas, screenX(_rules.x()), screenY(plane.height) - 3 + bob, ready ? 6.0F : plane.pitch, 1.0F);

    gfx::fillSmoothRoundRect(canvas, Middle - 46, 6, 92, 28, 14, Theme.surface);
    write(canvas, scoreText(_rules.score()).c_str(), Middle, 20, HeaderFont, Theme.text, Theme.surface);
    drawGap(canvas, 200, 20);
    if (ready) {
        gfx::fillSmoothRoundRect(canvas, Middle - 66, 200, 132, 30, 15, Theme.surface);
        write(canvas, "Flick to throw", Middle, 215, SmallFont, Theme.text, Theme.surface);
    } else if (plane.stalled && _rules.phase() == Phase::Flying) {
        gfx::fillSmoothRoundRect(canvas, Middle - 50, 44, 100, 28, 14, Danger);
        write(canvas, "Too slow", Middle, 58, SmallFont, White, Danger);
    }
}

void PaperGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y = 74;
    gfx::fillSmoothRoundRect(canvas, 24, 16, 192, 118, 26, Sky);
    gfx::fillSmoothRoundRect(canvas, 128, 16, 54, 118, 14, UpAir);
    for (int row = 0; row < 3; ++row) {
        const int y = 118 - rounded(std::fmod(seconds * 40.0F + static_cast<float>(row * 32), 96.0F));
        gfx::drawWideLine(canvas, 148, y + 7, 155, y, 1.6F, UpArrow);
        gfx::drawWideLine(canvas, 162, y + 7, 155, y, 1.6F, UpArrow);
    }
    // Down, and up again in the rising air.
    const float part = std::fmod(seconds / 3.2F, 1.0F);
    const float dive = std::sin(part * 6.2832F);
    drawPlane(canvas, 48 + rounded(part * 144.0F), Y + rounded(dive * 20.0F), -26.0F * std::cos(part * 6.2832F), 1.2F);
}

}  // namespace paper_pilot
