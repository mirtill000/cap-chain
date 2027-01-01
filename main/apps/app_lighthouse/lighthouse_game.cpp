/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "lighthouse_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/sector.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <cstring>
#include <hal/hal.h>

using motion_game::around;
using motion_game::Point;
using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr int BorderRadius  = 118;
constexpr int SeaEdge       = 114;
constexpr float Radians     = 3.14159265F / 180.0F;
constexpr float LastSeconds = 10.0F;
constexpr float DangerFrom  = 60.0F;
// The land is a straight coast behind the lighthouse.
constexpr float SandFrom  = 50.0F;
constexpr float GrassFrom = 60.0F;

constexpr std::uint32_t Sea       = 0x8A97D8;
constexpr std::uint32_t Wave      = 0xA3AEE4;
constexpr std::uint32_t Border    = 0x7C85CC;
constexpr std::uint32_t LightSoft = 0xD9D5D2;
constexpr std::uint32_t Light     = 0xFFF0B3;
constexpr std::uint32_t Sand      = 0xF2DDB4;
constexpr std::uint32_t Grass     = 0x9CCFA6;
constexpr std::uint32_t Tree      = 0x74B286;
constexpr std::uint32_t Rock      = 0x6B6A92;
constexpr std::uint32_t RockTop   = 0x8D8BB0;
constexpr std::uint32_t Dark      = 0x4A5196;
constexpr std::uint32_t Coral     = 0xEE7F6D;
constexpr std::uint32_t Teal      = 0x3FA7A0;
constexpr std::uint32_t White     = 0xFFFDF6;
constexpr std::uint32_t Gold      = 0xF6BE3F;
constexpr std::uint32_t Danger    = 0xE5535F;
constexpr std::uint32_t LostLife  = 0xB4B9E3;

struct Place {
    float angle;
    float distance;
    int size;
};
constexpr std::array<Place, 9> Rocks = {{{-104.0F, 33.0F, 6},
                                         {-80.0F, 30.0F, 5},
                                         {-55.0F, 33.0F, 7},
                                         {-27.0F, 31.0F, 5},
                                         {0.0F, 33.0F, 6},
                                         {28.0F, 31.0F, 7},
                                         {52.0F, 33.0F, 5},
                                         {79.0F, 31.0F, 7},
                                         {105.0F, 33.0F, 5}}};
constexpr std::array<Place, 8> Waves = {{{-90.0F, 88.0F, 6},
                                         {-66.0F, 60.0F, 5},
                                         {-42.0F, 96.0F, 6},
                                         {-14.0F, 72.0F, 5},
                                         {16.0F, 100.0F, 6},
                                         {38.0F, 64.0F, 5},
                                         {64.0F, 92.0F, 6},
                                         {92.0F, 70.0F, 5}}};
constexpr std::array<Place, 5> Trees = {
    {{158.0F, 82.0F, 9}, {171.0F, 94.0F, 11}, {186.0F, 80.0F, 8}, {202.0F, 88.0F, 10}, {214.0F, 92.0F, 7}}};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

void drawLight(lgfx::LGFX_Sprite& canvas, int x, int y, float degrees, float half, float reach, std::uint32_t color)
{
    const int radius = static_cast<int>(reach);
    // Its angles start from the right side.
    const gfx::Sector sector(radius, degrees - half - 90.0F, degrees + half - 90.0F);
    canvas.setColor(color);
    canvas.startWrite();
    for (int row = -radius; row <= radius; ++row) {
        const auto span = sector.row(row);
        if (span.last >= span.first) {
            canvas.writeFastHLine(x + span.first, y + row, span.last - span.first + 1);
        }
    }
    canvas.endWrite();
}

// The part of the sea circle farther than some distance from the center, towards some degrees.
void drawLand(lgfx::LGFX_Sprite& canvas, float degrees, float from, std::uint32_t color)
{
    const float side = std::sin(degrees * Radians);
    const float down = -std::cos(degrees * Radians);
    for (int row = -SeaEdge; row <= SeaEdge; ++row) {
        const float edge = std::sqrt(static_cast<float>(SeaEdge * SeaEdge - row * row));
        float left       = -edge;
        float right      = edge;
        const float rest = from - static_cast<float>(row) * down;
        if (std::abs(side) < 0.001F) {
            if (rest > 0.0F) {
                continue;
            }
        } else if (side > 0.0F) {
            left = std::max(left, rest / side);
        } else {
            right = std::min(right, rest / side);
        }
        const int first = static_cast<int>(std::ceil(left));
        const int width = static_cast<int>(std::floor(right)) - first + 1;
        if (width > 0) {
            canvas.drawFastHLine(Middle + first, Middle + row, width, color);
        }
    }
}

void drawTower(lgfx::LGFX_Sprite& canvas, int x, int y)
{
    gfx::fillSmoothCircle(canvas, x, y, 17, Coral);
    gfx::fillSmoothCircle(canvas, x, y, 13, White);
    gfx::fillSmoothCircle(canvas, x, y, 9, Coral);
    gfx::fillSmoothCircle(canvas, x, y, 6, Gold);
}

// Seen from above, with the bow towards some degrees.
void drawHull(lgfx::LGFX_Sprite& canvas, const Point& place, float heading, bool steamer, bool awake)
{
    const float size        = steamer ? 15.0F : 13.0F;
    const float width       = steamer ? 8.5F : 7.0F;
    const Point bow         = around(heading, size, place.x, place.y);
    const Point stern       = around(heading + 180.0F, size * 0.6F, place.x, place.y);
    const std::uint32_t top = awake ? White : Wave;
    gfx::drawWedgeLine(canvas, stern.x, stern.y, bow.x, bow.y, width, 1.5F, !awake ? Dark : (steamer ? Teal : Coral));
    if (steamer) {
        gfx::fillSmoothCircle(canvas, place.x, place.y, 4, top);
        const Point funnel = around(heading + 180.0F, 7.0F, place.x, place.y);
        gfx::fillSmoothCircle(canvas, funnel.x, funnel.y, 3, top);
    } else {
        const Point left  = around(heading - 100.0F, 7.0F, place.x, place.y);
        const Point right = around(heading + 100.0F, 7.0F, place.x, place.y);
        gfx::drawWideLine(canvas, left.x, left.y, right.x, right.y, 2.0F, top);
    }
}

}  // namespace

namespace lighthouse {

LighthouseGame::LighthouseGame() : _sea(motion_game::createSprite(ScreenSize, ScreenSize))
{
    if (_sea != nullptr) {
        drawSea(*_sea);
    }
}

LighthouseGame::~LighthouseGame() = default;

void LighthouseGame::start()
{
    _angle        = 0.0F;
    _time         = 0.0F;
    _beam_degrees = Narrow.degrees;
    _beam_reach   = Narrow.reach;
    _sparks.clear();
    _rules.start(GetHAL().randomU32());
}

void LighthouseGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _angle                  = controls.motion.angle();
    _time += Seconds;
    _sparks.step(Seconds, 0.0F, 2.0F);
    if (controls.okTapped) {
        _rules.toggleBeam();
        audio::play_effect({audio::EffectShape::Triangle, 520.0F, _rules.wide() ? 390.0F : 700.0F, 0.06F, 0.3F, 0.0F});
    }
    const float part = std::min(1.0F, Seconds * 14.0F);
    _beam_degrees += (_rules.beam().degrees - _beam_degrees) * part;
    _beam_reach += (_rules.beam().reach - _beam_reach) * part;
    showEvents(_rules.step(_angle, Seconds));
}

void LighthouseGame::showEvents(std::uint8_t events)
{
    using audio::EffectShape;
    if (events == NoEvent) {
        return;
    }
    const Boat& boat = _rules.lastBoat();
    const float x    = std::sin(boat.angle * Radians) * boat.distance;
    const float y    = -std::cos(boat.angle * Radians) * boat.distance;
    if ((events & SteamerAppears) != 0) {
        audio::play_effect({EffectShape::Triangle, 175.0F, 165.0F, 0.45F, 0.25F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 220.0F, 208.0F, 0.45F, 0.2F, 0.0F});
    }
    if ((events & Saved) != 0) {
        _sparks.burst(x, y, 10, 90.0F, 0.6F, 4.0F, Gold, GetHAL().randomU32());
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.08F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1175.0F, 1175.0F, 0.14F, 0.3F, 0.08F});
    }
    if ((events & Wrecked) != 0) {
        _sparks.burst(x, y, 14, 100.0F, 0.7F, 5.0F, Danger, GetHAL().randomU32());
        audio::play_effect({EffectShape::Noise, 900.0F, 200.0F, 0.35F, 0.4F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 330.0F, 110.0F, 0.4F, 0.35F, 0.0F});
    }
}

std::string LighthouseGame::summary() const
{
    return std::to_string(_rules.saved()) + (_rules.saved() == 1 ? " boat saved" : " boats saved");
}

/* --------------------------------- Drawing -------------------------------- */

void LighthouseGame::drawSea(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Theme.background);
    gfx::fillSmoothCircle(canvas, Middle, Middle, BorderRadius, Border);
    gfx::fillSmoothCircle(canvas, Middle, Middle, SeaEdge, Sea);
}

void LighthouseGame::drawBoat(lgfx::LGFX_Sprite& canvas, const Boat& boat) const
{
    if (boat.state == BoatState::None) {
        return;
    }
    const float direction = boat.angle - _angle;
    const Point place     = around(direction, std::min(boat.distance, SeaRadius - 10.0F), Middle, Middle);
    if (boat.state == BoatState::Sinking) {
        const float left = 1.0F - boat.seconds / Rules::SinkSeconds;
        gfx::fillSmoothCircle(canvas, place.x, place.y, 1 + static_cast<int>(8.0F * left), Danger);
        return;
    }
    if (boat.state == BoatState::Leaving) {
        // It turns before it goes.
        const float turned = std::min(1.0F, boat.seconds * 3.0F);
        drawHull(canvas, place, direction + 180.0F * (1.0F - turned), boat.steamer, true);
        return;
    }
    const float ring = boat.steamer ? 20.0F : 18.0F;
    if (boat.light > 0.0F) {
        gfx::fillArc(canvas, place.x, place.y, static_cast<int>(ring), static_cast<int>(ring) - 3, -90.0F,
                     -90.0F + 359.0F * boat.light, Gold);
    } else if (boat.distance < DangerFrom && std::fmod(_time, 0.4F) < 0.2F) {
        gfx::fillArc(canvas, place.x, place.y, static_cast<int>(ring), static_cast<int>(ring) - 2, 0.0F, 360.0F,
                     Danger);
    }
    drawHull(canvas, place, direction + 180.0F, boat.steamer, boat.lit);
}

void LighthouseGame::draw(lgfx::LGFX_Sprite& canvas)
{
    if (_sea != nullptr) {
        std::memcpy(canvas.getBuffer(), _sea->getBuffer(), _sea->bufferLength());
    } else {
        drawSea(canvas);
    }
    const auto place = [this](const Place& item, float move = 0.0F) {
        return around(item.angle - _angle, item.distance + move, Middle, Middle);
    };
    for (const auto& wave : Waves) {
        const Point middle = place(wave, 3.0F * std::sin(_time * 1.3F + wave.angle));
        const Point left   = around(wave.angle - _angle - 90.0F, static_cast<float>(wave.size), middle.x, middle.y);
        const Point right  = around(wave.angle - _angle + 90.0F, static_cast<float>(wave.size), middle.x, middle.y);
        gfx::drawWideLine(canvas, left.x, left.y, right.x, right.y, 1.5F, Wave);
    }
    drawLight(canvas, Middle, Middle, 0.0F, _beam_degrees, _beam_reach, LightSoft);
    drawLight(canvas, Middle, Middle, 0.0F, _beam_degrees * 0.72F, _beam_reach, Light);
    drawLand(canvas, 180.0F - _angle, SandFrom, Sand);
    drawLand(canvas, 180.0F - _angle, GrassFrom, Grass);
    for (const auto& tree : Trees) {
        const Point middle = place(tree);
        gfx::fillSmoothCircle(canvas, middle.x, middle.y, tree.size, Tree);
    }
    for (const auto& rock : Rocks) {
        const Point middle = place(rock);
        gfx::fillSmoothCircle(canvas, middle.x, middle.y, rock.size, Rock);
        gfx::fillSmoothCircle(canvas, middle.x - 1, middle.y - 1, rock.size - 3, RockTop);
    }
    for (const auto& boat : _rules.boats()) {
        drawBoat(canvas, boat);
    }
    drawTower(canvas, Middle, Middle);

    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            const float sine   = std::sin(_angle * Radians);
            const float cosine = std::cos(_angle * Radians);
            gfx::fillSmoothCircle(canvas, Middle + static_cast<int>(std::lround(spark.x * cosine + spark.y * sine)),
                                  Middle + static_cast<int>(std::lround(spark.y * cosine - spark.x * sine)),
                                  std::max(1, static_cast<int>(spark.currentRadius())), spark.color);
        }
    }

    for (int index = 0; index < Lives; ++index) {
        gfx::fillSmoothCircle(canvas, 12 + index * 14, 13, 5, index < _rules.lives() ? Coral : LostLife);
    }
    const float left = _rules.secondsLeft();
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), ScreenSize - 7, 14, SmallFont,
          left <= LastSeconds ? Danger : Theme.text, Theme.background, lgfx::textdatum_t::middle_right);
    write(canvas, std::to_string(_rules.score()).c_str(), 7, ScreenSize - 14, SmallFont, Theme.text, Theme.background,
          lgfx::textdatum_t::middle_left);
}

void LighthouseGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y        = 94;
    constexpr float Period = 5.0F;
    // From one boat to the other, first with the narrow light and then with the wide one.
    const float time  = std::fmod(seconds, Period);
    const bool wide   = time > Period / 2.0F;
    const float angle = -45.0F * std::cos(time * 2.0F * 3.14159265F / Period);
    motion_game::drawDevice(canvas, Middle, Y, angle, Theme.text, Border);
    gfx::fillSmoothCircle(canvas, Middle, Y, 46, Sea);
    drawLight(canvas, Middle, Y, angle, wide ? 30.0F : 11.0F, wide ? 34.0F : 45.0F, Light);
    for (const float place : {-42.0F, 42.0F}) {
        const bool lit = std::abs(angle - place) < (wide ? 28.0F : 12.0F);
        drawHull(canvas, around(place, wide && place > 0.0F ? 27.0F : 33.0F, Middle, Y), place + 180.0F, false, lit);
    }
    gfx::fillSmoothCircle(canvas, Middle, Y, 10, Coral);
    gfx::fillSmoothCircle(canvas, Middle, Y, 7, White);
    gfx::fillSmoothCircle(canvas, Middle, Y, 4, Gold);
}

}  // namespace lighthouse
