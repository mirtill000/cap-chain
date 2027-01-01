/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "slalom_game.h"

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
constexpr int SkierY        = 82;
constexpr float Radians     = 3.14159265F / 180.0F;
constexpr float TrackStep   = 5.0F;
constexpr float EndSeconds  = 1.2F;
constexpr float ShowSeconds = 0.8F;

constexpr std::uint32_t Snow      = 0xF4F8FD;
constexpr std::uint32_t Wave      = 0xE5EEF9;
constexpr std::uint32_t TrackLine = 0xCFDDEF;
constexpr std::uint32_t Ink       = 0x33507E;
constexpr std::uint32_t White     = 0xFFFFFF;
constexpr std::uint32_t Red       = 0xF0787A;
constexpr std::uint32_t Blue      = 0x6E9FDC;
constexpr std::uint32_t Done      = 0xB9CBE2;
constexpr std::uint32_t Green     = 0x6FBF9A;
constexpr std::uint32_t DarkGreen = 0x3F7F68;
constexpr std::uint32_t Trunk     = 0xA57F63;
constexpr std::uint32_t Suit      = 0xF6A94E;
constexpr std::uint32_t Skin      = 0xFFD9B8;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

void drawTree(lgfx::LGFX_Sprite& canvas, int x, int y, float size)
{
    const auto part = [size](float value) { return rounded(value * size); };
    // Its foot is where the skier hits it.
    gfx::fillSmoothRoundRect(canvas, x - part(14), y - 2, part(28), part(9), part(4), TrackLine);
    canvas.fillRect(x - 2, y - part(6), 5, part(9), Trunk);
    for (int layer = 0; layer < 3; ++layer) {
        const int base = y - part(5.0F + 9.0F * static_cast<float>(layer));
        const int half = part(14.0F - 3.0F * static_cast<float>(layer));
        const int top  = base - part(16);
        canvas.fillTriangle(x - half - 2, base + 1, x + half + 2, base + 1, x, top - 3, DarkGreen);
        canvas.fillTriangle(x - half, base - 1, x + half, base - 1, x, top, Green);
        canvas.fillTriangle(x - half / 3, top + part(6), x + half / 3, top + part(6), x, top, White);
    }
}

// Degrees from straight down, positive to the right.
void drawSkier(lgfx::LGFX_Sprite& canvas, float x, float y, float degrees, bool fallen)
{
    const float sine   = std::sin(degrees * Radians);
    const float cosine = std::cos(degrees * Radians);
    const auto at      = [&](float across, float ahead) -> motion_game::Point {
        return {rounded(x + across * cosine + ahead * sine), rounded(y - across * sine + ahead * cosine)};
    };
    const auto line = [&](float x1, float y1, float x2, float y2, float radius, std::uint32_t color) {
        const auto from = at(x1, y1);
        const auto to   = at(x2, y2);
        gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, radius, color);
    };
    if (fallen) {
        line(-14.0F, -8.0F, 10.0F, 10.0F, 1.6F, Ink);
        line(12.0F, -10.0F, -8.0F, 12.0F, 1.6F, Ink);
    } else {
        line(-4.0F, -13.0F, -4.0F, 14.0F, 1.6F, Ink);
        line(4.0F, -13.0F, 4.0F, 14.0F, 1.6F, Ink);
        // The poles.
        line(-8.0F, 2.0F, -14.0F, -10.0F, 0.8F, Ink);
        line(8.0F, 2.0F, 14.0F, -10.0F, 0.8F, Ink);
    }
    line(-6.0F, 0.0F, 6.0F, 0.0F, 6.2F, Ink);
    line(-6.0F, 0.0F, 6.0F, 0.0F, 4.2F, Suit);
    const auto head = at(0.0F, 3.0F);
    gfx::fillSmoothCircle(canvas, head.x, head.y, 7, Ink);
    gfx::fillSmoothCircle(canvas, head.x, head.y, 5, Skin);
    // The cap, seen from above.
    const auto cap = at(0.0F, 1.0F);
    gfx::fillSmoothCircle(canvas, cap.x, cap.y, 4, Red);
}

void drawPole(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t color)
{
    gfx::fillSmoothRoundRect(canvas, x - 5, y - 1, 11, 5, 2, TrackLine);
    gfx::fillSmoothRoundRect(canvas, x - 2, y - 26, 5, 28, 2, color);
}

}  // namespace

namespace ski_slalom {

void SlalomGame::start()
{
    _rules.start(GetHAL().randomU32());
    _tracks      = {};
    _next_track  = 0;
    _track_at    = 0.0F;
    _time        = 0.0F;
    _snow_pause  = 0.0F;
    _show_points = 0.0F;
    _show_error  = 0.0F;
    _ending      = EndSeconds;
    _snow.clear();
}

void SlalomGame::step(const motion_game::Controls& controls)
{
    using audio::EffectShape;
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _show_points = std::max(0.0F, _show_points - Seconds);
    _show_error  = std::max(0.0F, _show_error - Seconds);
    _snow.step(Seconds, 0.0F);
    if (_rules.over()) {
        _ending -= Seconds;
        return;
    }
    // The upper side goes down to lean forward.
    const auto events = _rules.step(controls.motion.tiltX(), -controls.motion.tiltY(), Seconds);
    const auto& skier = _rules.skier();
    if ((events & Passed) != 0) {
        _show_points     = ShowSeconds;
        const float tone = 587.0F * std::pow(2.0F, static_cast<float>(_rules.lastPoints() - 10) / 12.0F);
        audio::play_effect({EffectShape::Sine, tone, tone, 0.12F, 0.3F, 0.0F});
    }
    if ((events & (Missed | Fallen)) != 0) {
        _show_error = ShowSeconds;
        audio::play_effect({EffectShape::Triangle, 311.0F, 185.0F, 0.3F, 0.35F, 0.0F});
    }
    if ((events & Fallen) != 0) {
        audio::play_effect({EffectShape::Noise, 1500.0F, 300.0F, 0.4F, 0.4F, 0.0F});
        _snow.burst(skier.x, skier.y, 18, 110.0F, 0.8F, 5.0F, White, GetHAL().randomU32());
    }
    if ((events & Finished) != 0) {
        for (int note = 0; note < 4; ++note) {
            constexpr std::array<float, 4> Tones = {523.0F, 659.0F, 784.0F, 1047.0F};
            const float tone                     = Tones[static_cast<std::size_t>(note)];
            audio::play_effect({EffectShape::Sine, tone, tone, 0.2F, 0.3F, 0.11F * static_cast<float>(note)});
        }
    }

    if (skier.y - _track_at >= TrackStep) {
        _track_at            = skier.y;
        _tracks[_next_track] = {skier.x, skier.y, skier.angle, _rules.fallen() > 0.0F};
        _next_track          = (_next_track + 1) % _tracks.size();
    }
    // The skis scrape across the slope.
    _snow_pause -= Seconds;
    const float side = std::sin(skier.angle * Radians);
    if (_snow_pause <= 0.0F && _rules.fallen() <= 0.0F) {
        _snow_pause = 0.09F;
        audio::play_effect({EffectShape::Noise, 900.0F + 1400.0F * std::abs(side), 700.0F, 0.12F,
                            0.03F + 0.10F * std::abs(side), 0.0F});
        if (std::abs(side) > 0.35F) {
            for (int flake = 0; flake < 2; ++flake) {
                const float away = side > 0.0F ? -1.0F : 1.0F;
                _snow.add({skier.x + away * (5.0F + 4.0F * static_cast<float>(flake)), skier.y, away * 45.0F,
                           skier.speed * 0.55F, 0.45F, 0.45F, 3.5F, White});
            }
        }
    }
}

/* --------------------------------- Drawing -------------------------------- */

int SlalomGame::screenY(float y) const
{
    return SkierY + rounded(y - _rules.skier().y);
}

void SlalomGame::drawTracks(lgfx::LGFX_Sprite& canvas) const
{
    for (std::size_t index = 0; index + 1 < _tracks.size(); ++index) {
        const auto& from = _tracks[(_next_track + index) % _tracks.size()];
        const auto& to   = _tracks[(_next_track + index + 1) % _tracks.size()];
        if (from.y <= 0.0F || to.first || screenY(to.y) < 0) {
            continue;
        }
        const float across = 4.0F * std::cos(to.angle * Radians);
        for (const float side : {-across, across}) {
            canvas.drawLine(Middle + rounded(from.x + side), screenY(from.y), Middle + rounded(to.x + side),
                            screenY(to.y), TrackLine);
        }
    }
}

void SlalomGame::drawGate(lgfx::LGFX_Sprite& canvas, const Gate& gate) const
{
    const int y = screenY(gate.y);
    if (gate.y < 0.0F || y < -8 || y > ScreenSize + 30) {
        return;
    }
    const auto color = gate.done ? (gate.passed ? Green : Done) : (gate.red ? Red : Blue);
    const int left   = Middle + rounded(gate.x - gate.half) - 3;
    const int right  = Middle + rounded(gate.x + gate.half) + 3;
    // Each pole has its flag outside, so that the way stays free.
    drawPole(canvas, left, y, color);
    drawPole(canvas, right, y, color);
    const int wave = rounded(2.0F * std::sin(_time * 7.0F + gate.y));
    canvas.fillTriangle(left - 2, y - 26, left - 2, y - 12, left - 16, y - 19 + wave, color);
    canvas.fillTriangle(right + 3, y - 26, right + 3, y - 12, right + 17, y - 19 + wave, color);
}

void SlalomGame::drawFinish(lgfx::LGFX_Sprite& canvas) const
{
    const int y = screenY(_rules.finish());
    if (_rules.finish() <= 0.0F || y < -40 || y > ScreenSize + 10) {
        return;
    }
    for (int square = 0; square < 40; ++square) {
        const int row = square % 2;
        canvas.fillRect(square / 2 * 12 + 12 * row, y + row * 6, 12, 6, Ink);
        canvas.fillRect(square / 2 * 24, y, 12, 6, Ink);
    }
}

void SlalomGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    gfx::fillSmoothRoundRect(canvas, 6, 6, 58, 28, 14, Theme.accent);
    write(canvas, std::to_string(_rules.score()).c_str(), 35, 20, SmallFont, White, Theme.accent);
    // The way to the finish.
    constexpr int Width = 78;
    const float part    = static_cast<float>(_rules.passed()) / static_cast<float>(CourseGates);
    gfx::fillSmoothRoundRect(canvas, 78, 15, Width, 10, 5, TrackLine);
    gfx::fillSmoothRoundRect(canvas, 78, 15, std::max(10, rounded(part * Width)), 10, 5, Theme.accent);
    // The skis that are left.
    gfx::fillSmoothRoundRect(canvas, 170, 6, 64, 28, 14, _show_error > 0.0F ? Red : Theme.accent);
    for (int error = 0; error < AllowedErrors; ++error) {
        const bool left = error < _rules.errorsLeft();
        gfx::fillSmoothCircle(canvas, 186 + error * 16, 20, left ? 6 : 3, left ? White : TrackLine);
    }
}

void SlalomGame::draw(lgfx::LGFX_Sprite& canvas)
{
    const auto& skier = _rules.skier();
    canvas.fillScreen(Snow);
    // Soft waves of snow, that show the speed.
    for (int wave = 0; wave < 7; ++wave) {
        constexpr float Span = 280.0F;
        const float place    = static_cast<float>(wave) * 40.0F - skier.y;
        const int y          = rounded(place - Span * std::floor(place / Span)) - 20;
        const int x          = (wave * 83 + 20) % 200;
        gfx::fillSmoothRoundRect(canvas, x - 10, y, 60 + wave % 3 * 14, 6, 3, Wave);
    }
    drawTracks(canvas);
    drawFinish(canvas);

    // From the farthest one, that is higher on the screen.
    const auto things = [&](bool behind) {
        for (const auto& gate : _rules.gates()) {
            if ((gate.y <= skier.y) == behind) {
                drawGate(canvas, gate);
            }
        }
        for (const auto& tree : _rules.trees()) {
            const int y = screenY(tree.y);
            if ((tree.y <= skier.y) == behind && y > -10 && y < ScreenSize + 44) {
                drawTree(canvas, Middle + rounded(tree.x), y, tree.size);
            }
        }
    };
    things(true);
    drawSkier(canvas, static_cast<float>(Middle) + skier.x, static_cast<float>(SkierY), skier.angle,
              _rules.fallen() > 0.0F);
    things(false);
    for (const auto& flake : _snow.items()) {
        if (flake.alive()) {
            const int radius = std::max(1, rounded(flake.currentRadius()));
            gfx::fillSmoothCircle(canvas, Middle + rounded(flake.x), screenY(flake.y), radius + 1, Wave);
            gfx::fillSmoothCircle(canvas, Middle + rounded(flake.x), screenY(flake.y), radius, flake.color);
        }
    }
    drawTop(canvas);
    if (_show_points > 0.0F && !_rules.finished()) {
        const int x = std::clamp(Middle + rounded(skier.x), 24, ScreenSize - 24);
        write(canvas, ("+" + std::to_string(_rules.lastPoints())).c_str(), x,
              SkierY - 30 - rounded((ShowSeconds - _show_points) * 14.0F), SmallFont, Ink, Snow);
    }
}

void SlalomGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    const float side = std::sin(seconds * 2.0F);
    motion_game::drawDevice(canvas, Middle, 92, side * 16.0F, Theme.text, Theme.surface);
    drawPole(canvas, Middle - 34, 100, Red);
    drawPole(canvas, Middle + 34, 100, Red);
    drawSkier(canvas, static_cast<float>(Middle) + side * 18.0F, 92.0F, std::cos(seconds * 2.0F) * 35.0F, false);
}

}  // namespace ski_slalom
