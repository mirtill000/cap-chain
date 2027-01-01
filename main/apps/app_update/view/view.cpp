/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int CenterX = 120;

constexpr std::uint32_t TextColor     = 0x3F6B2A;
constexpr std::uint32_t CaptionColor  = 0x6A9450;
constexpr std::uint32_t ButtonColor   = 0xF6FCEE;
constexpr std::uint32_t OutlineColor  = 0x6A9450;
constexpr std::uint32_t BarBackground = 0xB7D89A;

constexpr int ButtonX      = 28;
constexpr int ButtonY      = 122;
constexpr int ButtonWidth  = 184;
constexpr int ButtonHeight = 44;
constexpr int ButtonStep   = 56;
constexpr int ButtonRadius = 18;
constexpr int Outline      = 4;

constexpr int BarY      = 148;
constexpr int BarHeight = 28;

const lgfx::LVGLFont CaptionFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont ButtonFont{&font_noto_sans_medium_24};

void configureSpring(uitk::AnimateValue& animation, float visualDuration, float bounce)
{
    auto& options          = animation.springOptions();
    options.visualDuration = visualDuration;
    options.bounce         = bounce;
}

void drawText(lgfx::LGFX_Sprite& canvas, const lgfx::LVGLFont& font, const std::string& text, int y,
              std::uint32_t color, std::uint32_t background)
{
    canvas.setFont(&font);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text.c_str(), CenterX, y);
}

// A single button sits halfway between the positions of two.
int firstButtonY(std::size_t count)
{
    return ButtonY + (count == 1 ? ButtonStep / 2 : 0);
}

}  // namespace

namespace update {

UpdateView::UpdateView()
{
    configureSpring(_selector_y, 0.3F, 0.3F);
    configureSpring(_bar_width, 0.4F, 0.0F);
    _selector_y.teleport(ButtonY);
    _bar_width.teleport(0);
}

void UpdateView::setContent(Content content)
{
    if (content == _content) {
        return;
    }
    if (!content.buttons.empty()) {
        const auto target = static_cast<float>(firstButtonY(content.buttons.size()) + content.selected * ButtonStep);
        if (content.buttons.size() == _content.buttons.size()) {
            _selector_y.move(target);
        } else {
            _selector_y.teleport(target);
        }
    }
    const float width = static_cast<float>(ButtonWidth * std::max(0, content.progress)) / 100.0F;
    if (_content.progress < 0) {
        _bar_width.teleport(width);
    } else {
        _bar_width.move(width);
    }
    _content = std::move(content);
    _dirty   = true;
}

void UpdateView::update(std::uint32_t now)
{
    const float seconds = static_cast<float>(now) / 1000.0F;
    _selector_y.update(seconds);
    _bar_width.update(seconds);
    const bool animating = !_selector_y.done() || !_bar_width.done();
    if (animating || _dirty) {
        _dirty = animating;
        draw();
        GetHAL().presentGfx();
    }
}

void UpdateView::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(BackgroundColor);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    drawText(canvas, CaptionFont, _content.caption, 36, CaptionColor, BackgroundColor);
    drawText(canvas, TitleFont, _content.title, 74, TextColor, BackgroundColor);

    if (_content.progress >= 0) {
        gfx::fillSmoothRoundRect(canvas, ButtonX, BarY, ButtonWidth, BarHeight, BarHeight / 2, BarBackground);
        const int width = std::clamp(static_cast<int>(std::lround(_bar_width.directValue())), BarHeight, ButtonWidth);
        gfx::fillSmoothRoundRect(canvas, ButtonX, BarY, width, BarHeight, BarHeight / 2, OutlineColor);
    }

    if (_content.buttons.empty()) {
        return;
    }
    const int selector_y = static_cast<int>(std::lround(_selector_y.directValue()));
    gfx::fillSmoothRoundRect(canvas, ButtonX - Outline, selector_y - Outline, ButtonWidth + Outline * 2,
                             ButtonHeight + Outline * 2, ButtonRadius + Outline, OutlineColor);
    int y = firstButtonY(_content.buttons.size());
    for (const auto& button : _content.buttons) {
        gfx::fillSmoothRoundRect(canvas, ButtonX, y, ButtonWidth, ButtonHeight, ButtonRadius, ButtonColor);
        drawText(canvas, ButtonFont, button, y + ButtonHeight / 2 - 1, TextColor, ButtonColor);
        y += ButtonStep;
    }
}

}  // namespace update
