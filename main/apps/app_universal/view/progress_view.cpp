/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "progress_view.h"

#include "theme.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int CenterX           = 120;
constexpr int SignY             = 58;
constexpr int SignRadius        = 24;
constexpr int WaveTravel        = 26;
constexpr std::uint32_t PulseMs = 450;
constexpr int TitleY            = 118;
constexpr int BarX              = 28;
constexpr int BarY              = 142;
constexpr int BarWidth          = 184;
constexpr int BarHeight         = 16;
constexpr int DetailY           = 179;
constexpr int HintY             = 212;

const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont DetailFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont HintFont{&font_noto_sans_semibold_16};

}  // namespace

namespace universal {

ProgressView::ProgressView()
{
    _progress.springOptions().visualDuration = 0.25F;
    _progress.springOptions().bounce         = 0.0F;
    _progress.teleport(0.0F);
}

void ProgressView::setContent(ProgressContent content)
{
    if (content == _content) {
        return;
    }
    if (content.steps > 0) {
        _progress.move(static_cast<float>(content.step) / static_cast<float>(content.steps));
    }
    _content = std::move(content);
    _dirty   = true;
}

void ProgressView::pulse(std::uint32_t now)
{
    _pulse_at = now;
    _pulsing  = true;
}

void ProgressView::update(std::uint32_t now)
{
    auto& toasts        = ::view::getToastManager();
    const bool toasting = toasts.update(now) || toasts.hasPending();
    _progress.update(static_cast<float>(now) / 1000.0F);
    const bool pulsing = _pulsing;
    _pulsing           = _pulsing && now - _pulse_at < PulseMs;
    if (_dirty || pulsing || toasting || !_progress.done()) {
        _dirty = _pulsing || toasting || !_progress.done();
        draw(now);
        toasts.draw(GetHAL().gfxCanvas(), Theme.background);
        GetHAL().presentGfx();
    }
}

void ProgressView::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    if (_pulsing) {
        const float phase = static_cast<float>(now - _pulse_at) / static_cast<float>(PulseMs);
        const auto color  = uitk::color::blend_in_opacity(uitk::color::Rgb_t(Theme.track),
                                                          uitk::color::Rgb_t(Theme.background), 1.0F - phase);
        gfx::fillSmoothCircle(canvas, CenterX, SignY, SignRadius + static_cast<int>(std::lround(phase * WaveTravel)),
                              color.toHex());
    }
    gfx::fillSmoothCircle(canvas, CenterX, SignY, SignRadius, Theme.accent);
    drawSign();

    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setTextColor(Theme.text);
    canvas.setFont(&TitleFont);
    canvas.drawString(_content.title.c_str(), CenterX, TitleY);
    const bool bar = _content.steps > 0;
    if (bar) {
        gfx::fillSmoothRoundRect(canvas, BarX, BarY, BarWidth, BarHeight, BarHeight / 2, Theme.track);
        const int width = static_cast<int>(std::lround(_progress.directValue() * BarWidth));
        gfx::fillSmoothRoundRect(canvas, BarX, BarY, std::clamp(width, BarHeight, BarWidth), BarHeight, BarHeight / 2,
                                 Theme.accent);
    }
    canvas.setFont(&DetailFont);
    canvas.drawString(_content.detail.c_str(), CenterX, bar ? DetailY : DetailY - 24);
    canvas.setFont(&HintFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(_content.hint.c_str(), CenterX, HintY);
}

void ProgressView::drawSign() const
{
    auto& canvas              = GetHAL().gfxCanvas();
    const std::uint32_t color = Theme.surface;
    switch (_content.sign) {
        case ProgressContent::Sign::Download:
            gfx::drawWideLine(canvas, CenterX, SignY - 10, CenterX, SignY + 8, 3, color);
            gfx::drawWideLine(canvas, CenterX - 8, SignY + 1, CenterX, SignY + 9, 3, color);
            gfx::drawWideLine(canvas, CenterX + 8, SignY + 1, CenterX, SignY + 9, 3, color);
            break;
        case ProgressContent::Sign::Paused:
            gfx::fillSmoothRoundRect(canvas, CenterX - 9, SignY - 10, 6, 20, 3, color);
            gfx::fillSmoothRoundRect(canvas, CenterX + 3, SignY - 10, 6, 20, 3, color);
            break;
        case ProgressContent::Sign::Failed:
            gfx::fillSmoothRoundRect(canvas, CenterX - 3, SignY - 13, 6, 17, 3, color);
            gfx::fillSmoothCircle(canvas, CenterX, SignY + 11, 3, color);
            break;
        default:
            gfx::fillSmoothCircle(canvas, CenterX, SignY, 9, color);
            break;
    }
}

}  // namespace universal
