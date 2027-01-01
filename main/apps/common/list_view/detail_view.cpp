/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "detail_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int CenterX    = 120;
constexpr int BarX       = 28;
constexpr int BarY       = 88;
constexpr int BarWidth   = 184;
constexpr int BarHeight  = 20;
constexpr int CardX      = 11;
constexpr int CardY      = 120;
constexpr int CardWidth  = 218;
constexpr int RowPitch   = 25;
constexpr int CardHeight = 110;
// The action takes the place of some of the space above.
constexpr std::uint32_t FrameMs = 33;
constexpr int ActionShift       = 38;
constexpr int ActionY           = 198;
constexpr int ActionHeight      = 34;
constexpr int WeakRssi          = -95;
constexpr int StrongRssi        = -35;

const lgfx::LVGLFont NameFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ActionFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont RowFont{&font_noto_sans_semibold_14};

}  // namespace

namespace view {

DetailView::DetailView(const ListTheme& theme) : _theme(theme)
{
    _level.springOptions().visualDuration = 0.5F;
    _level.springOptions().bounce         = 0.15F;
    _level.teleport(0.0F);
}

void DetailView::setContent(DetailContent content)
{
    _content = std::move(content);
    _level.move(!_content.received ? 0.0F
                                   : std::clamp(static_cast<float>(_content.rssi - WeakRssi) /
                                                    static_cast<float>(StrongRssi - WeakRssi),
                                                0.0F, 1.0F));
}

void DetailView::update(std::uint32_t now)
{
    _level.update(static_cast<float>(now) / 1000.0F);
    if (now - _drawn_at < FrameMs) {
        return;
    }
    _drawn_at = now;
    draw(now);
    getToastManager().draw(GetHAL().gfxCanvas(), _theme.background);
    GetHAL().presentGfx();
}

void DetailView::draw(std::uint32_t now)
{
    auto& canvas    = GetHAL().gfxCanvas();
    const int shift = _content.action.empty() ? 0 : ActionShift;
    // The first lines move less than the card.
    const int bar_y = BarY - shift * 4 / 5;
    canvas.fillScreen(_theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(_theme.background);
    canvas.setFont(&NameFont);
    canvas.setTextColor(_theme.text);
    canvas.drawString(fitText(canvas, &NameFont, _content.name, 176).c_str(), CenterX, 24 - shift / 5);
    canvas.setFont(&ValueFont);
    if (!_content.headline.empty()) {
        canvas.drawString(fitText(canvas, &ValueFont, _content.headline, 216).c_str(), CenterX, 74);
        drawRows();
        return;
    }
    drawBusyDot(canvas, 222, 26 - shift / 5, now, _theme.accent, _theme.background);
    canvas.drawString(_content.received ? (std::to_string(_content.rssi) + " dBm").c_str() : "No signal", CenterX,
                      60 - shift * 2 / 5);

    gfx::fillSmoothRoundRect(canvas, BarX, bar_y, BarWidth, BarHeight, BarHeight / 2, _theme.track);
    const int width = static_cast<int>(std::lround(_level.directValue() * BarWidth));
    if (width > 2) {
        gfx::fillSmoothRoundRect(canvas, BarX, bar_y, std::clamp(width, BarHeight, BarWidth), BarHeight, BarHeight / 2,
                                 _theme.accent);
    }
    drawRows();
}

void DetailView::drawRows() const
{
    auto& canvas     = GetHAL().gfxCanvas();
    const int card_y = _content.action.empty() ? CardY : CardY - ActionShift;
    if (!_content.action.empty()) {
        const std::uint32_t fill = _content.actionEnabled ? _theme.accent : _theme.background;
        gfx::fillSmoothRoundRect(canvas, CardX, ActionY, CardWidth, ActionHeight, ActionHeight / 2, fill);
        canvas.setTextDatum(lgfx::textdatum_t::middle_center);
        canvas.setBaseColor(fill);
        canvas.setFont(&ActionFont);
        canvas.setTextColor(_content.actionEnabled ? _theme.text : _theme.secondary);
        canvas.drawString(_content.action.c_str(), CenterX, ActionY + ActionHeight / 2);
    }
    gfx::fillSmoothRoundRect(canvas, CardX, card_y, CardWidth, CardHeight, 16, _theme.surface);
    canvas.setBaseColor(_theme.surface);
    canvas.setFont(&RowFont);
    int y = card_y + 17;
    for (const auto& [label, value] : _content.rows) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_left);
        canvas.setTextColor(_theme.secondary);
        canvas.drawString(label.c_str(), CardX + 14, y);
        canvas.setTextDatum(lgfx::textdatum_t::middle_right);
        canvas.setTextColor(_theme.text);
        canvas.drawString(value.c_str(), CardX + CardWidth - 14, y);
        y += RowPitch;
    }
}

}  // namespace view
