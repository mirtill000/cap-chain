/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pet_draw.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr std::uint32_t OutlineColor = 0x2F6B62;
constexpr std::uint32_t BodyColor    = 0x8FD6C2;
constexpr std::uint32_t BellyColor   = 0xDDF5EA;
constexpr std::uint32_t CheekColor   = 0xF7A9A0;
constexpr std::uint32_t LeafColor    = 0x9CCB5E;
constexpr std::uint32_t PetalColor   = 0xFFC64D;
constexpr std::uint32_t EggColor     = 0xFFF6DF;
constexpr std::uint32_t EggOutline   = 0xA9835A;
constexpr std::uint32_t ShineColor   = 0xFFFFFF;

class Painter {
public:
    Painter(lgfx::LGFX_Sprite& canvas, float x, float y, float size) : _canvas(canvas), _x(x), _y(y), _size(size)
    {
    }

    // Places are parts of the size, from the middle of the ground and upwards.
    void circle(float x, float y, float radius, std::uint32_t color, float outline = 0.0F)
    {
        gfx::fillSmoothCircle(_canvas, across(x), up(y), length(radius) + thickness(outline), color);
    }

    void line(float x1, float y1, float x2, float y2, float half, std::uint32_t color, float outline = 0.0F)
    {
        gfx::drawWideLine(_canvas, across(x1), up(y1), across(x2), up(y2),
                          std::max(1.0F, half * _size) + static_cast<float>(thickness(outline)), color);
    }

    void wedge(float x1, float y1, float x2, float y2, float r1, float r2, std::uint32_t color, float outline = 0.0F)
    {
        const auto extra = static_cast<float>(thickness(outline));
        gfx::drawWedgeLine(_canvas, across(x1), up(y1), across(x2), up(y2), r1 * _size + extra, r2 * _size + extra,
                           color);
    }

    // The middle of the bottom, then width and height.
    void blob(float x, float y, float width, float height, float radius, std::uint32_t color, float outline = 0.0F)
    {
        const int extra = thickness(outline);
        const int w     = length(width) + extra * 2;
        const int h     = length(height) + extra * 2;
        const int r     = std::min({length(radius) + extra, w / 2 - 1, h / 2 - 1});
        gfx::fillSmoothRoundRect(_canvas, across(x) - w / 2, up(y) - h + extra, w, h, std::max(1, r), color);
    }

private:
    int across(float x) const
    {
        return static_cast<int>(std::lround(_x + x * _size));
    }

    int up(float y) const
    {
        return static_cast<int>(std::lround(_y - y * _size));
    }

    int length(float value) const
    {
        return std::max(1, static_cast<int>(std::lround(value * _size)));
    }

    int thickness(float outline) const
    {
        return outline > 0.0F ? std::max(1, static_cast<int>(std::lround(outline * _size))) : 0;
    }

    lgfx::LGFX_Sprite& _canvas;
    float _x;
    float _y;
    float _size;
};

constexpr float Outline = 0.045F;

void drawEgg(Painter& painter, int warmth, const pet::Pose& pose)
{
    const float lean = pose.sway * 0.12F + pose.lean * 0.16F;
    const float y    = pose.hop;
    for (const bool outline : {true, false}) {
        const std::uint32_t color = outline ? EggOutline : EggColor;
        const float extra         = outline ? Outline : 0.0F;
        // Circles that get smaller faster and faster.
        for (int step = 0; step <= 8; ++step) {
            const float t = static_cast<float>(step) / 8.0F;
            painter.circle(lean * t, 0.33F + 0.3F * t + y, 0.32F - 0.11F * t * t, color, extra);
        }
    }
    painter.circle(-0.14F + lean * 0.3F, 0.42F + y, 0.07F, BodyColor);
    painter.circle(0.15F + lean * 0.2F, 0.27F + y, 0.09F, BodyColor);
    painter.circle(0.09F + lean, 0.62F + y, 0.055F, BodyColor);
    // The crack gets longer as it warms up.
    constexpr float Crack[][2] = {{-0.26F, 0.52F}, {-0.14F, 0.58F}, {-0.05F, 0.50F},
                                  {0.05F, 0.57F},  {0.14F, 0.49F},  {0.25F, 0.55F}};
    for (int index = 0; index < std::min(warmth, 5); ++index) {
        painter.line(Crack[index][0] + lean * 0.6F, Crack[index][1] + y, Crack[index + 1][0] + lean * 0.6F,
                     Crack[index + 1][1] + y, 0.02F, EggOutline);
    }
}

void drawLeaves(Painter& painter, pet::Stage stage, float top, float root, float sway)
{
    const float tip = root + sway * 0.05F;
    painter.line(root, top - 0.02F, tip, top + 0.14F, 0.03F, OutlineColor);
    const auto leaf = [&painter, top, tip](float side) {
        for (const bool outline : {true, false}) {
            painter.wedge(tip + side * 0.05F, top + 0.15F, tip + side * 0.19F, top + 0.22F, 0.03F, 0.07F,
                          outline ? OutlineColor : LeafColor, outline ? 0.03F : 0.0F);
        }
    };
    leaf(1.0F);
    if (stage == pet::Stage::Baby) {
        return;
    }
    leaf(-1.0F);
    if (stage != pet::Stage::Adult) {
        return;
    }
    for (const bool outline : {true, false}) {
        for (int petal = 0; petal < 5; ++petal) {
            const float angle = 1.5708F + static_cast<float>(petal) * 1.2566F;
            painter.circle(tip + std::cos(angle) * 0.085F, top + 0.29F + std::sin(angle) * 0.085F, 0.06F,
                           outline ? OutlineColor : PetalColor, outline ? 0.03F : 0.0F);
        }
    }
    painter.circle(tip, top + 0.29F, 0.05F, EggColor);
}

}  // namespace

namespace pet {

void draw(lgfx::LGFX_Sprite& canvas, const Pet& pet, int x, int y, int size, const Pose& pose)
{
    const Stage stage = pet.stage();
    if (stage == Stage::Egg) {
        Painter painter(canvas, static_cast<float>(x), static_cast<float>(y), static_cast<float>(size));
        drawEgg(painter, pet.warmth(), pose);
        return;
    }

    const float grown = stage == Stage::Baby ? 0.84F : (stage == Stage::Young ? 0.92F : 1.0F);
    Painter painter(canvas, static_cast<float>(x), static_cast<float>(y), static_cast<float>(size) * grown);
    const Mood mood    = pet.mood();
    const float width  = 0.84F * (1.0F + pose.squash);
    const float height = 0.72F * (1.0F - pose.squash);
    const float ground = pose.hop + 0.05F;
    const float top    = ground + height;
    // The face moves more than the body, as on a ball.
    const float tilt = pose.lean * 0.05F;
    const float turn = pose.lean * 0.09F;

    drawLeaves(painter, stage, top, tilt, pose.sway + (mood == Mood::Tired || mood == Mood::Asleep ? 1.5F : 0.0F));
    for (const bool outline : {true, false}) {
        const std::uint32_t color = outline ? OutlineColor : BodyColor;
        const float extra         = outline ? Outline : 0.0F;
        const float step          = 0.05F * std::sin(pose.stride);
        painter.blob(-0.2F, pose.hop + std::max(0.0F, step), 0.2F, 0.13F, 0.06F, color, extra);
        painter.blob(0.2F, pose.hop + std::max(0.0F, -step), 0.2F, 0.13F, 0.06F, color, extra);
    }
    painter.blob(tilt, ground, width, height, 0.36F, OutlineColor, Outline);
    painter.blob(tilt, ground, width, height, 0.36F, BodyColor);
    painter.blob(tilt, ground + 0.03F, width * 0.56F, height * 0.42F, 0.2F, BellyColor);

    const float eyes = ground + height * 0.62F;
    for (const float side : {-1.0F, 1.0F}) {
        const float eye = side * 0.19F + turn;
        painter.circle(side * 0.32F + turn, eyes - 0.1F, 0.055F, CheekColor);
        if (pose.eyesClosed || mood == Mood::Asleep) {
            painter.line(eye - 0.06F, eyes, eye, eyes - 0.025F, 0.02F, OutlineColor);
            painter.line(eye, eyes - 0.025F, eye + 0.06F, eyes, 0.02F, OutlineColor);
            continue;
        }
        if (pose.dizzy) {
            painter.line(eye - 0.05F, eyes - 0.05F, eye + 0.05F, eyes + 0.05F, 0.02F, OutlineColor);
            painter.line(eye - 0.05F, eyes + 0.05F, eye + 0.05F, eyes - 0.05F, 0.02F, OutlineColor);
            continue;
        }
        painter.circle(eye, eyes, 0.06F, OutlineColor);
        painter.circle(eye + 0.02F, eyes + 0.025F, 0.02F, ShineColor);
        if (mood == Mood::Tired) {
            painter.line(eye - 0.075F, eyes + 0.05F, eye + 0.075F, eyes + 0.05F, 0.03F, BodyColor);
        }
    }

    const float mouth = eyes - 0.1F;
    if (pose.mouthOpen || pose.dizzy) {
        painter.circle(turn, mouth - 0.01F, 0.06F, OutlineColor);
        painter.circle(turn, mouth - 0.03F, 0.03F, CheekColor);
    } else if (mood == Mood::Hungry || mood == Mood::Bored || mood == Mood::Tired) {
        painter.line(turn - 0.055F, mouth - 0.03F, turn, mouth, 0.02F, OutlineColor);
        painter.line(turn, mouth, turn + 0.055F, mouth - 0.03F, 0.02F, OutlineColor);
    } else {
        painter.line(turn - 0.055F, mouth, turn, mouth - 0.035F, 0.02F, OutlineColor);
        painter.line(turn, mouth - 0.035F, turn + 0.055F, mouth, 0.02F, OutlineColor);
    }
}

}  // namespace pet
