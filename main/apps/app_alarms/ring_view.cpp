/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ring_view.h"

#include "alarm_theme.h"

#include <M5GFX.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <cstring>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int ScreenSize           = 240;
constexpr std::uint32_t FrameMs    = 33;
constexpr std::uint32_t DurationMs = 2 * 60 * 1000;
constexpr int MinimumVolume        = 40;

const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};
// Digits only.
const lgfx::LVGLFont ClockFont{&font_noto_sans_semibold_64};

std::unique_ptr<lgfx::LGFX_Sprite> createSprite()
{
    auto sprite = std::make_unique<lgfx::LGFX_Sprite>(&GetHAL().gfxCanvas());
    sprite->setColorDepth(GetHAL().gfxCanvas().getColorDepth());
    sprite->setPsram(true);
    if (sprite->createSprite(ScreenSize, ScreenSize) == nullptr) {
        return nullptr;
    }
    return sprite;
}

void copy(const lgfx::LGFX_Sprite& from, lgfx::LGFX_Sprite& to)
{
    std::memcpy(to.getBuffer(), from.getBuffer(), from.bufferLength());
}

void drawBell(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t color)
{
    canvas.fillSmoothCircle(x, y - 19, 4, color);
    canvas.fillSmoothRoundRect(x - 14, y - 17, 28, 36, 14, color);
    canvas.fillSmoothRoundRect(x - 20, y + 9, 40, 9, 4, color);
    canvas.fillSmoothCircle(x, y + 22, 5, color);
}

}  // namespace

namespace alarms {

RingView::RingView(std::string title, std::string subtitle, bool loud, std::uint32_t now)
    : _title(std::move(title)), _subtitle(std::move(subtitle)), _started_at(now), _drawn_at(now - FrameMs)
{
    // Without memory it only plays.
    _behind = createSprite();
    _canvas = _behind != nullptr ? createSprite() : nullptr;
    if (_canvas != nullptr) {
        copy(GetHAL().gfxCanvas(), *_behind);
    }
    // A key held for the app does not answer.
    screen_off::waitForRelease();
    if (const int volume = GetHAL().getSpeakerVolume(); loud && volume < MinimumVolume) {
        if (GetHAL().setSpeakerVolume(MinimumVolume)) {
            _usual_volume = volume;
        }
    }
    // After the volume: at zero it would not even try.
    _sound.start(now);
}

RingView::~RingView()
{
    _sound.stop();
    if (_usual_volume) {
        GetHAL().setSpeakerVolume(*_usual_volume);
    }
    if (_canvas != nullptr) {
        copy(*_behind, GetHAL().gfxCanvas());
        GetHAL().presentGfx();
    }
    // The answer is not for the app.
    screen_off::waitForRelease();
}

RingView::Answer RingView::update(std::uint32_t now)
{
    screen_off::stayOn();
    screen_off::endFade();
    _sound.update(now);
    switch (_key_manager.update()) {
        case input::KeyEvent::OkPressed:
        case input::KeyEvent::Home:
            return Answer::Stop;
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            return Answer::Later;
        default:
            break;
    }
    if (now - _started_at >= DurationMs) {
        return Answer::Ignored;
    }
    if (_canvas != nullptr && now - _drawn_at >= FrameMs) {
        _drawn_at = now;
        draw(now - _started_at);
        copy(*_canvas, GetHAL().gfxCanvas());
        GetHAL().presentGfx();
    }
    return Answer::None;
}

void RingView::draw(std::uint32_t elapsed)
{
    auto& canvas = *_canvas;
    canvas.fillScreen(Theme.background);
    const float seconds = static_cast<float>(elapsed) / 1000.0F;
    // A wave leaves the bell each second.
    const float wave = seconds - std::floor(seconds);
    const int radius = 34 + static_cast<int>(wave * 16.0F);
    canvas.fillSmoothCircle(120, 66, radius, Theme.track);
    canvas.fillSmoothCircle(120, 66, 36, Theme.accent);
    drawBell(canvas, 120 + static_cast<int>(std::lround(std::sin(seconds * 40.0F) * 2.5F)), 65, 0xFFFFFF);

    const auto text = [&canvas](const lgfx::LVGLFont& font, std::uint32_t color, const std::string& value, int y) {
        canvas.setFont(&font);
        canvas.setTextColor(color);
        canvas.drawString(value.c_str(), ScreenSize / 2, y);
    };
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    const bool digits = _title.find_first_not_of("0123456789:") == std::string::npos;
    text(digits ? ClockFont : ValueFont, Theme.text, _title, 136);
    text(TitleFont, Theme.secondary, _subtitle, 178);
    text(TextFont, Theme.text, "OK to stop", 204);
    text(TextFont, Theme.secondary, "Arrows for 5 more minutes", 224);
}

}  // namespace alarms
