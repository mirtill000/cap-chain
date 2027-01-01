/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "meteor_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/gfx/fill_polygon.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr float Radians     = 3.14159265F / 180.0F;
constexpr float EndSeconds  = 1.4F;
constexpr float ShowSeconds = 1.4F;

constexpr std::uint32_t Sky        = 0x4F578F;
constexpr std::uint32_t FarStar    = 0x7C85BC;
constexpr std::uint32_t NearStar   = 0xB9C0E6;
constexpr std::uint32_t Ink        = 0x2E355F;
constexpr std::uint32_t White      = 0xFFFFFF;
constexpr std::uint32_t Hull       = 0xF9FAFF;
constexpr std::uint32_t Wing       = 0xF39AAE;
constexpr std::uint32_t Window     = 0x86CBEE;
constexpr std::uint32_t Flame      = 0xF8C95B;
constexpr std::uint32_t FlameEdge  = 0xF29A62;
constexpr std::uint32_t ShotColor  = 0xFFE58A;
constexpr std::uint32_t ShieldTint = 0x9FE0EE;

constexpr std::array<std::uint32_t, 4> RockColors = {0xD9BFA5, 0xC7B8DC, 0xB9CBB6, 0xE3B9A6};
constexpr std::array<std::uint32_t, 4> PitColors  = {0xBC9F83, 0xA696C2, 0x99AF96, 0xC79784};

constexpr std::size_t Corners = 9;
// How far each corner is from the center.
constexpr std::array<std::array<float, Corners>, 4> RockShapes = {{
    {1.00F, 0.86F, 1.04F, 0.92F, 1.02F, 0.80F, 1.00F, 0.96F, 0.86F},
    {0.92F, 1.05F, 0.88F, 1.00F, 0.82F, 1.02F, 0.94F, 1.04F, 0.90F},
    {1.03F, 0.94F, 0.84F, 1.02F, 0.98F, 0.88F, 1.04F, 0.84F, 0.98F},
    {0.88F, 1.00F, 1.02F, 0.82F, 1.04F, 0.94F, 0.86F, 1.02F, 1.00F},
}};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont BigFont{&font_noto_sans_semibold_24};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

gfx::Polygon rockShape(const meteor_field::Rock& rock, float x, float y, float radius)
{
    gfx::Polygon shape;
    const auto& corners = RockShapes[rock.kind % RockShapes.size()];
    for (std::size_t corner = 0; corner < Corners; ++corner) {
        const float angle = (rock.angle + 360.0F * static_cast<float>(corner) / static_cast<float>(Corners)) * Radians;
        const float away  = radius * corners[corner];
        shape.add({x + away * std::sin(angle), y - away * std::cos(angle)});
    }
    return shape;
}

void drawRock(lgfx::LGFX_Sprite& canvas, const meteor_field::Rock& rock, float x, float y)
{
    const float radius = meteor_field::rockRadius(rock.size);
    const auto color   = RockColors[rock.kind % RockColors.size()];
    const auto pit     = PitColors[rock.kind % PitColors.size()];
    gfx::fillPolygon(canvas, rockShape(rock, x, y, radius), Ink);
    gfx::fillPolygon(canvas, rockShape(rock, x, y, radius - 2.6F), color);
    if (rock.size == 0) {
        return;
    }
    // Two craters that turn with it.
    const float sine   = std::sin(rock.angle * Radians);
    const float cosine = std::cos(rock.angle * Radians);
    const auto crater  = [&](float across, float down, float size) {
        gfx::fillSmoothCircle(canvas, rounded(x + (across * cosine - down * sine) * radius),
                               rounded(y + (across * sine + down * cosine) * radius), rounded(size * radius), pit);
    };
    crater(-0.32F, -0.22F, 0.22F);
    crater(0.36F, 0.30F, 0.15F);
}

// Flame from 0 to 1.
void drawShip(lgfx::LGFX_Sprite& canvas, float x, float y, float heading, float flame, float size)
{
    const float sine   = std::sin(heading * Radians) * size;
    const float cosine = std::cos(heading * Radians) * size;
    const auto at      = [&](float across, float down) -> gfx::Point {
        return {x + across * cosine - down * sine, y + across * sine + down * cosine};
    };
    const auto shape = [&](std::initializer_list<gfx::Point> points, std::uint32_t color) {
        gfx::Polygon polygon;
        for (const auto& point : points) {
            polygon.add(at(point.x, point.y));
        }
        gfx::fillPolygon(canvas, polygon, color);
    };
    if (flame > 0.05F) {
        shape({{-4.5F, 7.0F}, {4.5F, 7.0F}, {0.0F, 9.0F + 11.0F * flame}}, FlameEdge);
        shape({{-2.6F, 7.0F}, {2.6F, 7.0F}, {0.0F, 8.0F + 6.5F * flame}}, Flame);
    }
    shape({{0.0F, -15.0F}, {12.5F, 11.5F}, {0.0F, 7.5F}, {-12.5F, 11.5F}}, Ink);
    shape({{0.0F, -4.0F}, {9.0F, 9.0F}, {0.0F, 5.0F}, {-9.0F, 9.0F}}, Wing);
    shape({{0.0F, -11.0F}, {4.6F, 5.5F}, {0.0F, 4.0F}, {-4.6F, 5.5F}}, Hull);
    const auto window = at(0.0F, -1.5F);
    gfx::fillSmoothCircle(canvas, rounded(window.x), rounded(window.y), std::max(1, rounded(2.0F * size)), Window);
}

void drawStar(lgfx::LGFX_Sprite& canvas, float x, float y, float radius, float angle)
{
    const auto star = [&](float size, std::uint32_t color) {
        gfx::Polygon shape;
        for (int point = 0; point < 10; ++point) {
            const float turn = (angle + 36.0F * static_cast<float>(point)) * Radians;
            const float away = point % 2 == 0 ? size : size * 0.55F;
            shape.add({x + away * std::sin(turn), y - away * std::cos(turn)});
        }
        gfx::fillPolygon(canvas, shape, color);
    };
    star(radius + 3.0F, Ink);
    star(radius, Flame);
}

// Also on the other side of the screen when it is across the edge.
template <typename Draw>
void around(float x, float y, float reach, const Draw& draw)
{
    constexpr float Size = meteor_field::FieldSize;
    for (const float across : {0.0F, x < reach ? Size : (x > Size - reach ? -Size : 0.0F)}) {
        for (const float down : {0.0F, y < reach ? Size : (y > Size - reach ? -Size : 0.0F)}) {
            draw(x + across, y + down);
            if (y >= reach && y <= Size - reach) {
                break;
            }
        }
        if (x >= reach && x <= Size - reach) {
            break;
        }
    }
}

}  // namespace

namespace meteor_field {

void MeteorGame::start()
{
    _rules.start(GetHAL().randomU32());
    _dust.clear();
    _time        = 0.0F;
    _ending      = EndSeconds;
    _show_wave   = ShowSeconds;
    _show_points = 0.0F;
}

void MeteorGame::step(const motion_game::Controls& controls)
{
    using audio::EffectShape;
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _show_wave   = std::max(0.0F, _show_wave - Seconds);
    _show_points = std::max(0.0F, _show_points - Seconds);
    _dust.step(Seconds, 0.0F, 0.8F);
    if (_rules.over()) {
        _ending -= Seconds;
        return;
    }
    const int wave    = _rules.wave();
    const auto events = _rules.step(controls.motion.tiltX(), controls.motion.tiltY(), controls.okHeld, Seconds);
    if ((events & Fired) != 0) {
        audio::play_effect({EffectShape::Triangle, 1250.0F, 620.0F, 0.07F, 0.16F, 0.0F});
    }
    if ((events & Broken) != 0) {
        const int size    = _rules.eventSize();
        const float pitch = 900.0F - 250.0F * static_cast<float>(size);
        audio::play_effect(
            {EffectShape::Noise, pitch, pitch * 0.3F, 0.16F + 0.08F * static_cast<float>(size), 0.32F, 0.0F});
        _dust.burst(_rules.eventX(), _rules.eventY(), 5 + 3 * size, 70.0F, 0.6F, 3.4F, 0xE8D9C8, GetHAL().randomU32());
    }
    if ((events & Crashed) != 0) {
        audio::play_effect({EffectShape::Noise, 700.0F, 90.0F, 0.6F, 0.5F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 330.0F, 82.0F, 0.6F, 0.35F, 0.0F});
        _dust.burst(_rules.eventX(), _rules.eventY(), 22, 120.0F, 1.0F, 5.0F, FlameEdge, GetHAL().randomU32());
    }
    if ((events & Caught) != 0) {
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.10F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1175.0F, 1175.0F, 0.18F, 0.3F, 0.09F});
    }
    if ((events & Cleared) != 0) {
        _show_points = ShowSeconds;
        for (int note = 0; note < 3; ++note) {
            constexpr std::array<float, 3> Tones = {523.0F, 659.0F, 784.0F};
            const float tone                     = Tones[static_cast<std::size_t>(note)];
            audio::play_effect({EffectShape::Sine, tone, tone, 0.16F, 0.3F, 0.10F * static_cast<float>(note)});
        }
    }
    if (_rules.wave() != wave) {
        _show_wave = ShowSeconds;
    }
}

void MeteorGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    write(canvas, std::to_string(_rules.score()).c_str(), 12, 17, SmallFont, White, Sky,
          lgfx::textdatum_t::middle_left);
    // The ships that are left, with the one that flies.
    for (int ship = 0; ship < _rules.ships(); ++ship) {
        drawShip(canvas, 226.0F - 17.0F * static_cast<float>(ship), 18.0F, 0.0F, 0.0F, 0.6F);
    }
    // The time, only when it is about to end.
    if (_rules.timeLeft() < 15.0F && !_rules.over()) {
        write(canvas, std::to_string(static_cast<int>(std::ceil(_rules.timeLeft()))).c_str(), Middle, 18, BigFont,
              Flame, Sky);
    }
}

void MeteorGame::draw(lgfx::LGFX_Sprite& canvas)
{
    canvas.fillScreen(Sky);
    for (int star = 0; star < 26; ++star) {
        const int x = (star * 97 + 31) % ScreenSize;
        const int y = (star * 61 + star * star * 7 + 13) % ScreenSize;
        if (x < 70 && y < 32) {
            // The score is there.
            continue;
        }
        canvas.fillRect(x, y, star % 4 == 0 ? 3 : 2, star % 4 == 0 ? 3 : 2, star % 4 == 0 ? NearStar : FarStar);
    }
    for (const auto& rock : _rules.rocks()) {
        if (rock.alive()) {
            around(rock.x, rock.y, rockRadius(rock.size) * 1.1F,
                   [&](float x, float y) { drawRock(canvas, rock, x, y); });
        }
    }
    // Blinks before it goes away.
    if (_rules.starThere() && (_rules.starLeft() > 2.0F || std::fmod(_time, 0.3F) < 0.18F)) {
        around(_rules.starX(), _rules.starY(), 14.0F, [&](float x, float y) {
            drawStar(canvas, x, y, StarRadius + std::sin(_time * 6.0F), std::sin(_time * 2.0F) * 18.0F);
        });
    }
    for (const auto& shot : _rules.shots()) {
        if (shot.left > 0.0F) {
            gfx::fillSmoothCircle(canvas, rounded(shot.x), rounded(shot.y), 3, ShotColor);
        }
    }
    for (const auto& dot : _dust.items()) {
        if (dot.alive()) {
            gfx::fillSmoothCircle(canvas, rounded(dot.x), rounded(dot.y), std::max(1, rounded(dot.currentRadius())),
                                  dot.color);
        }
    }
    if (!_rules.shipGone() && _rules.ships() > 0) {
        const auto& ship  = _rules.ship();
        const float flame = ship.thrust * (0.8F + 0.2F * std::sin(_time * 50.0F));
        const float left  = _rules.shield();
        around(ship.x, ship.y, 22.0F, [&](float x, float y) {
            if (left > 0.8F || (left > 0.0F && std::fmod(left, 0.2F) > 0.1F)) {
                canvas.drawCircle(rounded(x), rounded(y), 20, ShieldTint);
                canvas.drawCircle(rounded(x), rounded(y), 21, ShieldTint);
            }
            drawShip(canvas, x, y, ship.heading, flame, 1.0F);
        });
    }
    drawTop(canvas);
    if (_show_points > 0.0F) {
        write(canvas, ("Clear! +" + std::to_string(_rules.lastPoints())).c_str(), Middle, 84, BigFont, White, Sky);
    } else if (_show_wave > 0.0F) {
        write(canvas, ("Wave " + std::to_string(_rules.wave())).c_str(), Middle, 84, BigFont, White, Sky);
    }
    if (_rules.triple() > 0.0F) {
        constexpr int Width = 80;
        const int part      = std::max(6, rounded(_rules.triple() / TripleSeconds * static_cast<float>(Width)));
        gfx::fillSmoothRoundRect(canvas, Middle - Width / 2, 228, part, 6, 3, ShotColor);
    }
}

void MeteorGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    const float side = std::sin(seconds * 1.8F);
    motion_game::drawDevice(canvas, Middle, 92, side * 16.0F, Theme.text, Theme.surface);
    drawShip(canvas, static_cast<float>(Middle) + side * 18.0F, 92.0F, 90.0F * side, std::abs(side), 1.3F);
}

}  // namespace meteor_field
