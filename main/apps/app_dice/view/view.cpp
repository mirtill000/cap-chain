/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int ScreenWidth = 240;
constexpr int TextY       = 208;

constexpr std::uint32_t OutlineColor = 0xB23A5B;
constexpr std::uint32_t FaceColor    = 0xFFF8F4;
constexpr std::uint32_t PipColor     = 0xB23A5B;
constexpr std::uint32_t TextColor    = 0x8A2C47;

constexpr float Pi                     = 3.14159265F;
constexpr std::uint32_t RollMs         = 560;
constexpr std::uint32_t SettleStepMs   = 110;
constexpr std::uint32_t FaceIntervalMs = 70;
constexpr float HopHeight              = 34.0F;

const lgfx::LVGLFont HintFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont TotalFont{&font_noto_sans_semibold_32};

struct Slot {
    float x;
    float y;
    float size;
    float angle;
};

// One layout for each number of dice.
constexpr Slot Layouts[dice::MaximumDice][dice::MaximumDice] = {
    {{120, 98, 112, -5}, {240, 98, 0, 0}, {240, 98, 0, 0}, {240, 98, 0, 0}},
    {{68, 98, 86, -7}, {172, 98, 86, 6}, {260, 98, 0, 0}, {260, 98, 0, 0}},
    {{120, 52, 68, 4}, {74, 136, 68, -8}, {166, 136, 68, 7}, {260, 136, 0, 0}},
    {{76, 52, 68, -6}, {164, 52, 68, 5}, {76, 136, 68, 7}, {164, 136, 68, -5}},
};

int randomFace()
{
    // Rejecting the last incomplete group keeps the six faces equally likely.
    constexpr std::uint32_t Limit = UINT32_MAX - UINT32_MAX % 6U;
    std::uint32_t value           = 0;
    do {
        value = GetHAL().randomU32();
    } while (value >= Limit);
    return static_cast<int>(value % 6U) + 1;
}

void configureSpring(uitk::AnimateValue& animation, float visualDuration, float bounce)
{
    auto& options          = animation.springOptions();
    options.visualDuration = visualDuration;
    options.bounce         = bounce;
}

std::uint32_t settleTime(int index)
{
    return RollMs + static_cast<std::uint32_t>(index) * SettleStepMs;
}

class DiePainter {
public:
    DiePainter(lgfx::LGFX_Sprite& canvas, float x, float y, float size, float degrees)
        : _canvas(canvas),
          _x(x),
          _y(y),
          _size(size),
          _cos(std::cos(degrees * Pi / 180.0F)),
          _sin(std::sin(degrees * Pi / 180.0F))
    {
    }

    void draw(int value)
    {
        const float radius = _size * 0.24F;
        const float border = std::max(2.0F, _size * 0.06F);
        square(_size * 0.5F, radius, OutlineColor);
        square(_size * 0.5F - border, radius - border, FaceColor);

        const float step = _size * 0.24F;
        if (value % 2 == 1) {
            pip(0, 0);
        }
        if (value >= 2) {
            pip(-step, -step);
            pip(step, step);
        }
        if (value >= 4) {
            pip(step, -step);
            pip(-step, step);
        }
        if (value == 6) {
            pip(-step, 0);
            pip(step, 0);
        }
    }

private:
    lgfx::LGFX_Sprite& _canvas;
    float _x;
    float _y;
    float _size;
    float _cos;
    float _sin;

    int screenX(float x, float y) const
    {
        return static_cast<int>(std::lround(_x + x * _cos - y * _sin));
    }

    int screenY(float x, float y) const
    {
        return static_cast<int>(std::lround(_y + x * _sin + y * _cos));
    }

    void square(float half, float radius, std::uint32_t color)
    {
        const float edge = half - radius;
        const int x[]    = {screenX(-edge, -edge), screenX(edge, -edge), screenX(edge, edge), screenX(-edge, edge)};
        const int y[]    = {screenY(-edge, -edge), screenY(edge, -edge), screenY(edge, edge), screenY(-edge, edge)};
        _canvas.fillTriangle(x[0], y[0], x[1], y[1], x[2], y[2], color);
        _canvas.fillTriangle(x[0], y[0], x[2], y[2], x[3], y[3], color);
        for (int corner = 0; corner < 4; ++corner) {
            const int next = (corner + 1) % 4;
            gfx::drawWideLine(_canvas, x[corner], y[corner], x[next], y[next], radius, color);
        }
    }

    void pip(float x, float y)
    {
        const int radius = std::max(1, static_cast<int>(std::lround(_size * 0.085F)));
        gfx::fillSmoothCircle(_canvas, screenX(x, y), screenY(x, y), radius, PipColor);
    }
};

}  // namespace

namespace dice {

void DiceView::init(std::uint32_t now)
{
    for (auto& die : _dice) {
        configureSpring(die.x, 0.35F, 0.25F);
        configureSpring(die.y, 0.35F, 0.25F);
        configureSpring(die.size, 0.35F, 0.25F);
        configureSpring(die.angle, 0.6F, 0.3F);
        die.value = randomFace();
    }
    placeDice(true);
    update(now);
}

void DiceView::placeDice(bool teleport)
{
    for (int index = 0; index < MaximumDice; ++index) {
        const Slot& slot                                      = Layouts[_count - 1][index];
        auto& die                                             = _dice[static_cast<std::size_t>(index)];
        const std::pair<uitk::AnimateValue*, float> targets[] = {
            {&die.x, slot.x}, {&die.y, slot.y}, {&die.size, slot.size}, {&die.angle, slot.angle}};
        for (const auto& [animation, target] : targets) {
            if (teleport) {
                animation->teleport(target);
            } else {
                animation->move(target);
            }
        }
    }
}

bool DiceView::setCount(int count)
{
    if (count < 1 || count > MaximumDice) {
        return false;
    }
    _count  = count;
    _rolled = false;
    placeDice(false);
    return true;
}

void DiceView::roll(std::uint32_t now)
{
    _rolling        = true;
    _rolled         = false;
    _settled        = 0;
    _roll_started   = now;
    _last_face_tick = now;
    for (int index = 0; index < _count; ++index) {
        auto& die          = _dice[static_cast<std::size_t>(index)];
        const float target = Layouts[_count - 1][index].angle;
        die.angle.teleport(target + (index % 2 == 0 ? -360.0F : 360.0F));
        die.angle.move(target);
    }
}

void DiceView::update(std::uint32_t now)
{
    bool animating = false;
    for (auto& die : _dice) {
        for (auto* animation : {&die.x, &die.y, &die.size, &die.angle}) {
            animation->update(static_cast<float>(now) / 1000.0F);
            animating = animating || !animation->done();
        }
    }

    if (_rolling) {
        const std::uint32_t elapsed = now - _roll_started;
        const int settled           = _settled;
        while (_settled < _count && elapsed >= settleTime(_settled)) {
            _dice[static_cast<std::size_t>(_settled)].value = randomFace();
            ++_settled;
        }
        if (_settled == _count) {
            _rolling = false;
            _rolled  = true;
            audio::play_ui_sfx(audio::UiSfx::Confirm);
        } else if (_settled != settled) {
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        } else if (now - _last_face_tick >= FaceIntervalMs) {
            _last_face_tick = now;
            for (int index = _settled; index < _count; ++index) {
                auto& value = _dice[static_cast<std::size_t>(index)].value;
                // Always show a different face, so the die never looks stuck.
                value = (value + static_cast<int>(GetHAL().randomU32() % 5U)) % 6 + 1;
            }
            audio::play_note(76, 0.015F, 0.25F);
        }
        _dirty = true;
    }

    if (animating || _dirty) {
        // Draw once more after the last animated frame to leave the dice at rest.
        _dirty = animating || _rolling;
        draw(GetHAL().gfxCanvas(), now);
        GetHAL().presentGfx();
    }
}

void DiceView::draw(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const
{
    canvas.fillScreen(BackgroundColor);

    int total = 0;
    for (int index = 0; index < MaximumDice; ++index) {
        // AnimateValue only exposes mutable accessors.
        auto& die        = const_cast<Die&>(_dice[static_cast<std::size_t>(index)]);
        const float size = die.size.directValue();
        if (index < _count) {
            total += die.value;
        }
        if (size < 12.0F) {
            continue;
        }

        float hop = 0.0F;
        if (_rolling && index >= _settled && index < _count) {
            const float progress = static_cast<float>(now - _roll_started) / static_cast<float>(settleTime(index));
            hop                  = std::sin(std::min(progress, 1.0F) * Pi) * HopHeight;
        }
        DiePainter(canvas, die.x.directValue(), die.y.directValue() - hop, size, die.angle.directValue())
            .draw(die.value);
    }

    if (_rolling) {
        return;
    }
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setTextColor(TextColor);
    canvas.setBaseColor(BackgroundColor);
    if (_rolled) {
        char text[8] = {};
        std::snprintf(text, sizeof(text), "%d", total);
        canvas.setFont(&TotalFont);
        canvas.drawString(text, ScreenWidth / 2, TextY);
    } else {
        canvas.setFont(&HintFont);
        canvas.drawString("Shake to roll!", ScreenWidth / 2, TextY);
    }
}

}  // namespace dice
