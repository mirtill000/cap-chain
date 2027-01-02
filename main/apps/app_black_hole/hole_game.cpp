/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hole_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::drawDot;
using motion_game::write;

namespace {

using black_hole::Kind;
using black_hole::Shape;
using black_hole::Thing;
using black_hole::Vector;

constexpr int ScreenSize     = 240;
constexpr int Middle         = ScreenSize / 2;
constexpr float GrownShown   = 1.6F;
constexpr float LastSeconds  = 10.0F;
constexpr float FirstScale   = 15.0F;
constexpr float SmallestSeen = 0.7F;

constexpr std::uint32_t Street   = 0xB9BDCB;
constexpr std::uint32_t Line     = 0xD9DCE6;
constexpr std::uint32_t Pavement = 0xE4E3EA;
constexpr std::uint32_t Paved    = 0xD3D0DE;
constexpr std::uint32_t Garden   = 0xC4DEA8;
constexpr std::uint32_t Park     = 0xA9D193;
constexpr std::uint32_t Country  = 0x9CC788;
constexpr std::uint32_t Abyss    = 0x1B1333;
constexpr std::uint32_t Depth    = 0x33265C;
constexpr std::uint32_t Rim      = 0x9C8AD6;
constexpr std::uint32_t White    = 0xFFFFFF;
constexpr std::uint32_t Cone     = 0xF08A4B;
constexpr std::uint32_t Gold     = 0xF4C14F;
constexpr std::uint32_t Wood     = 0xA9754A;
constexpr std::uint32_t Bush     = 0x6DAA5C;
constexpr std::uint32_t Leaves   = 0x4F9457;
constexpr std::uint32_t Sunny    = 0x7DBB6C;
constexpr std::uint32_t Trunk    = 0x8A6748;
constexpr std::uint32_t Glass    = 0x53617F;
constexpr std::uint32_t Water    = 0x8FCBE8;
constexpr std::uint32_t Stone    = 0xF1EEE6;
constexpr std::uint32_t Wall     = 0xA79FBB;
constexpr std::uint32_t WallDark = 0x8C83A4;
constexpr std::uint32_t Alert    = 0xE0705A;

constexpr std::array<std::uint32_t, 4> Cars      = {0xE0705A, 0x5B8FDC, 0xF7F7FA, 0xF2B544};
constexpr std::array<std::uint32_t, 4> Roofs     = {0xE0785F, 0xC9654F, 0xB98563, 0xD99A5B};
constexpr std::array<std::uint32_t, 4> RoofLight = {0xEB9179, 0xD97C66, 0xCB9B7A, 0xE8B077};
constexpr std::array<std::uint32_t, 4> Tops      = {0xE3DDEF, 0xD6E2EF, 0xEFE3D3, 0xDDEAE0};

constexpr std::array<const char*, black_hole::Kinds> Names = {
    "", "", "Benches", "Bushes", "Trees", "Cars", "Vans", "Fountains", "Houses", "Buildings", "Towers"};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

// How tall things lean away from the middle, as from a real height.
struct View {
    float scale;
    // Of the place in the middle, whole: what does not move stays still with the others.
    float left;
    float top;

    Vector at(const Vector& place) const
    {
        return {std::round(place.x * scale) - left + Middle, std::round(place.y * scale) - top + Middle};
    }
    Vector above(const Vector& seen, float height) const
    {
        const float eye  = 300.0F / scale;
        const float lean = std::min(0.3F, height / std::max(1.0F, eye - height));
        return {seen.x + (seen.x - Middle) * lean, seen.y + (seen.y - Middle) * lean};
    }
};

void box(lgfx::LGFX_Sprite& canvas, const Vector& middle, float across, float along, int radius, std::uint32_t color)
{
    const int left   = rounded(middle.x - across);
    const int top    = rounded(middle.y - along);
    const int width  = std::max(1, rounded(middle.x + across) - left);
    const int height = std::max(1, rounded(middle.y + along) - top);
    if (radius < 2) {
        canvas.fillRect(left, top, width, height, color);
    } else {
        gfx::fillSmoothRoundRect(canvas, left, top, width, height, radius, color);
    }
}

// The two sides that are seen between the ground and the roof.
void walls(lgfx::LGFX_Sprite& canvas, const Vector& ground, const Vector& roof, float across, float along)
{
    const auto side = [&canvas](float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                                std::uint32_t color) {
        canvas.fillTriangle(rounded(x1), rounded(y1), rounded(x2), rounded(y2), rounded(x3), rounded(y3), color);
        canvas.fillTriangle(rounded(x1), rounded(y1), rounded(x3), rounded(y3), rounded(x4), rounded(y4), color);
    };
    const float x = roof.x > ground.x ? -across : across;
    const float y = roof.y > ground.y ? -along : along;
    side(ground.x + x, ground.y - along, roof.x + x, roof.y - along, roof.x + x, roof.y + along, ground.x + x,
         ground.y + along, WallDark);
    side(ground.x - across, ground.y + y, roof.x - across, roof.y + y, roof.x + across, roof.y + y, ground.x + across,
         ground.y + y, Wall);
}

void drawCar(lgfx::LGFX_Sprite& canvas, const Vector& seen, const Thing& thing, float across, float along, float size)
{
    const bool van     = thing.kind == Kind::Van;
    const bool side    = thing.turned;
    const auto color   = van ? std::uint32_t{0xFBF9FE} : Cars[thing.look];
    const int radius   = std::max(1, rounded(0.6F * size));
    const float front  = thing.speed.x + thing.speed.y < 0.0F ? -1.0F : 1.0F;
    const auto forward = [&](float part) -> Vector {
        return side ? Vector{seen.x + front * part * across, seen.y} : Vector{seen.x, seen.y + front * part * along};
    };
    box(canvas, seen, across, along, radius, color);
    if (size < 2.4F) {
        return;
    }
    const float wide = (side ? along : across) * 0.72F;
    const float deep = 0.38F * size;
    const auto pane = [&](float part) { box(canvas, forward(part), side ? deep : wide, side ? wide : deep, 1, Glass); };
    pane(van ? 0.72F : 0.34F);
    if (van) {
        box(canvas, forward(-0.25F), side ? across * 0.55F : wide, side ? wide : along * 0.55F, 2,
            Cars[thing.look % 2]);
    } else {
        pane(-0.55F);
    }
}

// Seen from above with its middle there. The size is the scale, smaller for what is falling.
void drawThing(lgfx::LGFX_Sprite& canvas, const View& view, const Thing& thing, const Vector& seen, float size)
{
    const Shape& shape = black_hole::shapeOf(thing.kind);
    const float across = (thing.turned ? shape.along : shape.across) * size;
    const float along  = (thing.turned ? shape.across : shape.along) * size;
    const Vector roof  = view.above(seen, shape.height * size / view.scale);
    switch (thing.kind) {
        case Kind::Cone:
            if (across < 1.6F) {
                // Too far for a circle.
                box(canvas, seen, 1.0F, 1.0F, 0, Cone);
                break;
            }
            drawDot(canvas, seen.x, seen.y, across, Cone);
            drawDot(canvas, seen.x, seen.y, across * 0.5F, White);
            break;
        case Kind::Clock:
            drawDot(canvas, seen.x, seen.y, std::max(5.0F, across * 1.5F), Gold);
            drawDot(canvas, seen.x, seen.y, std::max(3.6F, across * 1.1F), White);
            drawDot(canvas, seen.x, seen.y, std::max(1.3F, across * 0.3F), Glass);
            break;
        case Kind::Bench:
            box(canvas, seen, across, along, 1, Wood);
            break;
        case Kind::Bush:
            drawDot(canvas, seen.x, seen.y, across, Bush);
            if (across > 3.0F) {
                drawDot(canvas, seen.x - across * 0.2F, seen.y - across * 0.2F, across * 0.55F, Sunny);
            }
            break;
        case Kind::Tree:
            if (std::abs(roof.x - seen.x) + std::abs(roof.y - seen.y) > across * 0.7F) {
                drawDot(canvas, seen.x, seen.y, std::max(1.0F, across * 0.25F), Trunk);
            }
            drawDot(canvas, roof.x, roof.y, across, Leaves);
            drawDot(canvas, roof.x - across * 0.2F, roof.y - across * 0.2F, across * 0.6F, Sunny);
            break;
        case Kind::Car:
        case Kind::Van:
            drawCar(canvas, seen, thing, across, along, size);
            break;
        case Kind::Fountain:
            drawDot(canvas, seen.x, seen.y, across, Stone);
            drawDot(canvas, seen.x, seen.y, across * 0.8F, Water);
            drawDot(canvas, seen.x, seen.y, across * 0.25F, Stone);
            break;
        case Kind::House:
            walls(canvas, seen, roof, across, along);
            box(canvas, roof, across, along, 1, Roofs[thing.look]);
            box(canvas, {roof.x - across * 0.5F, roof.y}, across * 0.5F, along, 1, RoofLight[thing.look]);
            break;
        case Kind::Block:
            walls(canvas, seen, roof, across, along);
            box(canvas, roof, across, along, 2, Tops[thing.look]);
            box(canvas, {roof.x, roof.y - along * 0.45F}, across * 0.35F, along * 0.16F, 1, Wall);
            box(canvas, {roof.x, roof.y + along * 0.35F}, across * 0.45F, along * 0.2F, 1, Water);
            break;
        case Kind::Tower:
            walls(canvas, seen, roof, across, along);
            box(canvas, roof, across, along, 3, Tops[(thing.look + 1U) % 4U]);
            drawDot(canvas, roof.x, roof.y, across * 0.6F, Rim);
            drawDot(canvas, roof.x, roof.y, across * 0.46F, Tops[(thing.look + 1U) % 4U]);
            box(canvas, {roof.x - across * 0.16F, roof.y}, across * 0.05F, across * 0.24F, 1, Rim);
            box(canvas, {roof.x + across * 0.16F, roof.y}, across * 0.05F, across * 0.24F, 1, Rim);
            box(canvas, roof, across * 0.16F, across * 0.05F, 1, Rim);
            break;
    }
}

// Low things first, then what stands above them.
int layerOf(Kind kind)
{
    return kind < Kind::Tree || kind == Kind::Car || kind == Kind::Van || kind == Kind::Fountain
               ? 0
               : (kind < Kind::Block ? 1 : 2);
}

float scaleFor(float radius)
{
    return FirstScale * std::pow(radius, -0.64F);
}

}  // namespace

namespace black_hole {

void HoleGame::start()
{
    _rules.start(GetHAL().randomU32());
    _dust.clear();
    _scale       = scaleFor(_rules.radius());
    _time        = 0.0F;
    _since_grown = GrownShown;
    _pop_pause   = 0.0F;
}

void HoleGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _since_grown += Seconds;
    _pop_pause = std::max(0.0F, _pop_pause - Seconds);
    _dust.step(Seconds);
    const float before = _rules.secondsLeft();
    showEvents(_rules.step({controls.motion.tiltX(), controls.motion.tiltY()}, Seconds));
    _scale += (scaleFor(_rules.radius()) - _scale) * std::min(1.0F, Seconds * 2.5F);
    if (const float left = _rules.secondsLeft(); left <= LastSeconds && std::ceil(left) != std::ceil(before)) {
        audio::play_effect({EffectShape::Square, 880.0F, 880.0F, 0.05F, 0.15F, 0.0F});
    }
}

void HoleGame::showEvents(std::uint8_t events)
{
    if ((events & Large) != 0) {
        const float tone = 420.0F / std::pow(_rules.radius(), 0.5F);
        audio::play_effect({EffectShape::Sine, tone * 2.0F, tone * 0.6F, 0.28F, 0.35F, 0.0F});
        _dust.burst(Middle, Middle, 8, 70.0F + _rules.radius() * _scale, 0.5F, 3.5F, Rim, GetHAL().randomU32());
        _pop_pause = 0.08F;
    } else if ((events & Small) != 0 && _pop_pause <= 0.0F) {
        const float tone = 620.0F + 40.0F * static_cast<float>(_rules.swallowed() % 7);
        audio::play_effect({EffectShape::Sine, tone, tone * 0.5F, 0.09F, 0.25F, 0.0F});
        _pop_pause = 0.06F;
    }
    if ((events & Time) != 0) {
        audio::play_effect({EffectShape::Triangle, 1175.0F, 1568.0F, 0.18F, 0.3F, 0.05F});
    }
    if ((events & Grown) != 0) {
        _since_grown = 0.0F;
        duo::feel::pulse(0.4F);
        audio::play_effect({EffectShape::Triangle, 523.0F, 784.0F, 0.2F, 0.28F, 0.08F});
    }
    if ((events & Cleared) != 0) {
        duo::feel::pulse(1.0F);
    }
}

std::string HoleGame::summary() const
{
    if (_rules.left() == 0) {
        return "The whole city!";
    }
    return std::to_string(_rules.swallowed()) + " things swallowed";
}

/* --------------------------------- Drawing -------------------------------- */

void HoleGame::drawGround(lgfx::LGFX_Sprite& canvas) const
{
    const float s = _scale;
    const View view{s, std::round(_rules.place().x * s), std::round(_rules.place().y * s)};
    const auto rect = [&](float left, float top, float right, float bottom, int radius, std::uint32_t color) {
        const Vector from = view.at({left, top});
        const Vector to   = view.at({right, bottom});
        const int x       = std::max(-30, static_cast<int>(from.x));
        const int y       = std::max(-30, static_cast<int>(from.y));
        const int width   = std::min(ScreenSize + 30, static_cast<int>(to.x)) - x;
        const int height  = std::min(ScreenSize + 30, static_cast<int>(to.y)) - y;
        if (width <= 0 || height <= 0 || x >= ScreenSize || y >= ScreenSize || x + width <= 0 || y + height <= 0) {
            return;
        }
        if (radius < 2) {
            canvas.fillRect(x, y, width, height, color);
        } else {
            gfx::fillSmoothRoundRect(canvas, x, y, width, height, radius, color);
        }
    };
    constexpr float Border = CityHalf + 4.0F;
    const float side       = std::max(std::abs(_rules.place().x), std::abs(_rules.place().y));
    if (side + static_cast<float>(Middle + 4) / s < Border - 3.0F) {
        canvas.fillScreen(Street);
    } else {
        // The country around is seen.
        canvas.fillScreen(Country);
        rect(-Border, -Border, Border, Border, rounded(3.0F * s), Street);
    }
    // The middle of the streets, in short lines.
    if (s > 3.5F) {
        const float reach = static_cast<float>(Middle) / s + 2.0F;
        for (int street = 1; street < BlocksAcross; ++street) {
            const float line = static_cast<float>(street) * BlockEvery - CityHalf;
            for (const bool upright : {true, false}) {
                const float middle = upright ? _rules.place().y : _rules.place().x;
                const float away   = line - (upright ? _rules.place().x : _rules.place().y);
                if (std::abs(away) > reach) {
                    continue;
                }
                for (float along = std::floor((middle - reach) / 5.0F) * 5.0F; along < middle + reach; along += 5.0F) {
                    const float crossing = std::abs(std::remainder(along + 1.0F + CityHalf, BlockEvery));
                    if (std::abs(along) > CityHalf || crossing < StreetWide / 2.0F) {
                        continue;
                    }
                    upright ? rect(line - 0.12F, along, line + 0.12F, along + 2.0F, 0, Line)
                            : rect(along, line - 0.12F, along + 2.0F, line + 0.12F, 0, Line);
                }
            }
        }
    }
    constexpr float Half = (BlockEvery - StreetWide) / 2.0F;
    for (int row = 0; row < BlocksAcross; ++row) {
        for (int column = 0; column < BlocksAcross; ++column) {
            const float x   = (static_cast<float>(column) + 0.5F) * BlockEvery - CityHalf;
            const float y   = (static_cast<float>(row) + 0.5F) * BlockEvery - CityHalf;
            const auto kind = _rules.ground(column, row);
            rect(x - Half, y - Half, x + Half, y + Half, rounded(1.6F * s), Pavement);
            const float inner = Half - 1.6F;
            rect(x - inner, y - inner, x + inner, y + inner, s > 5.0F ? rounded(s) : 0,
                 kind == Ground::Park ? Park : (kind == Ground::Garden ? Garden : Paved));
        }
    }
}

void HoleGame::drawHole(lgfx::LGFX_Sprite& canvas) const
{
    const float radius = _rules.radius() * _scale;
    constexpr auto At  = static_cast<float>(Middle);
    drawDot(canvas, At, At, radius + 2.5F, Rim);
    drawDot(canvas, At, At, radius, Depth);
    drawDot(canvas, At, At, radius * 0.82F, Abyss);
    // Something turns down there.
    for (int arm = 0; arm < 9; ++arm) {
        const float part  = static_cast<float>(arm) / 9.0F;
        const float angle = _time * 2.6F + part * 9.0F;
        const float away  = radius * (0.72F - 0.6F * part);
        drawDot(canvas, At + std::cos(angle) * away, At + std::sin(angle) * away, std::max(0.8F, radius * 0.05F), Rim);
    }
    // How much is missing to the next kind.
    const int inner = rounded(radius) + 5;
    gfx::fillArc(canvas, Middle, Middle, inner + 3, inner, -90.0F, 270.0F, Theme.surface);
    if (const float part = _rules.towardsNext(); part > 0.01F) {
        gfx::fillArc(canvas, Middle, Middle, inner + 3, inner, -90.0F, -90.0F + 360.0F * part, Gold);
    }
}

void HoleGame::drawThings(lgfx::LGFX_Sprite& canvas) const
{
    const float s = _scale;
    const View view{s, std::round(_rules.place().x * s), std::round(_rules.place().y * s)};
    for (int layer = -1; layer < 3; ++layer) {
        for (const auto& thing : _rules.things()) {
            const bool falling = thing.fallen > 0.0F;
            if (thing.gone || falling != (layer < 0) || (layer >= 0 && layerOf(thing.kind) != layer)) {
                continue;
            }
            const auto& shape = shapeOf(thing.kind);
            const float large = std::max(shape.across, shape.along) * s;
            Vector seen       = view.at(thing.place);
            if (large < SmallestSeen || !motion_game::shows(seen.x, seen.y, large * 1.5F)) {
                continue;
            }
            if (falling) {
                drawThing(canvas, view, thing, seen, s * (1.0F - thing.fallen * 0.85F));
                continue;
            }
            // What is over the hole and too large for it trembles.
            const float dx = thing.place.x - _rules.place().x;
            const float dy = thing.place.y - _rules.place().y;
            if (!_rules.fits(thing.kind) && std::abs(dx) < shape.across + _rules.radius() * 0.4F &&
                std::abs(dy) < shape.along + _rules.radius() * 0.4F) {
                seen.x += std::sin(_time * 40.0F) * 1.2F;
            }
            drawThing(canvas, view, thing, seen, s);
        }
    }
}

void HoleGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    const float left  = _rules.secondsLeft();
    const bool ending = left <= LastSeconds;
    gfx::fillSmoothRoundRect(canvas, Middle - 66, 6, 132, 30, 15, Theme.surface);
    gfx::fillSmoothRoundRect(canvas, Middle - 62, 10, 48, 22, 11, ending ? Alert : Theme.accent);
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), Middle - 38, 21, SmallFont, White,
          ending ? Alert : Theme.accent);
    write(canvas, std::to_string(_rules.score()).c_str(), Middle + 26, 21, HeaderFont, Theme.text, Theme.surface);
    if (_since_grown < GrownShown) {
        const std::string text = std::string(Names[static_cast<std::size_t>(_rules.newest())]) + " fit!";
        const int y            = 72 - rounded(std::min(1.0F, _since_grown * 5.0F) * 14.0F);
        gfx::fillSmoothRoundRect(canvas, Middle - 72, y - 15, 144, 30, 15, Theme.text);
        write(canvas, text.c_str(), Middle, y, HeaderFont, White, Theme.text);
    }
}

void HoleGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawGround(canvas);
    drawHole(canvas);
    drawThings(canvas);
    for (const auto& item : _dust.items()) {
        if (item.alive()) {
            drawDot(canvas, item.x, item.y, std::max(0.8F, item.currentRadius()), item.color);
        }
    }
    drawTop(canvas);
}

void HoleGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    gfx::fillSmoothRoundRect(canvas, 24, 16, 192, 140, 26, Street);
    gfx::fillSmoothRoundRect(canvas, 24, 16, 192, 46, 20, Garden);
    gfx::fillSmoothRoundRect(canvas, 24, 116, 192, 40, 20, Garden);
    // It goes along the street, and what it meets falls in.
    const float part = std::fmod(seconds / 3.6F, 1.0F);
    const float x    = 50.0F + part * 140.0F;
    const float size = 10.0F + part * 11.0F;
    const View view{6.0F, 0.0F, 0.0F};
    drawDot(canvas, x, 89.0F, size + 2.5F, Rim);
    drawDot(canvas, x, 89.0F, size, Depth);
    drawDot(canvas, x, 89.0F, size * 0.82F, Abyss);
    constexpr Kind Met[] = {Kind::Cone, Kind::Bench, Kind::Cone, Kind::Car};
    for (int index = 0; index < 4; ++index) {
        Thing thing;
        thing.kind        = Met[index];
        thing.turned      = true;
        thing.speed.x     = -1.0F;
        const float place = 82.0F + static_cast<float>(index) * 31.0F;
        const float down  = std::clamp((x + 6.0F - place) / 16.0F, 0.0F, 1.0F);
        if (down < 1.0F) {
            drawThing(canvas, view, thing, {place, 89.0F}, 6.0F * (1.0F - 0.85F * down));
        }
    }
    for (int index = 0; index < 4; ++index) {
        Thing tree;
        tree.kind = index == 2 ? Kind::House : Kind::Tree;
        drawThing(canvas, view, tree, {52.0F + static_cast<float>(index) * 46.0F, 38.0F}, index == 2 ? 3.6F : 6.0F);
    }
}

}  // namespace black_hole
