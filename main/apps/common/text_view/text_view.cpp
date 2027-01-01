/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "text_view.h"

#include "plain_text.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int ScreenSize = 240;
constexpr int CardX      = 11;
constexpr int CardY      = 40;
constexpr int CardWidth  = 218;
constexpr int CardHeight = 164;
constexpr int CardRadius = 16;
constexpr int TextX      = CardX + 14;
constexpr int TextWidth  = CardWidth - 36;
constexpr int TextY      = CardY + 10;
constexpr int LinePitch  = 24;
constexpr int ShownLines = 6;
constexpr int BarX       = CardX + CardWidth - 12;

const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_18};

}  // namespace

namespace view {

std::vector<std::string> wrapText(lgfx::LGFX_Sprite& canvas, const void* font, const std::string& text, int width)
{
    const auto* gfx_font = static_cast<const lgfx::LVGLFont*>(font);
    const auto fits      = [&canvas, gfx_font, width](const std::string& line) {
        return canvas.textWidth(line.c_str(), gfx_font) <= width;
    };
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        std::string line;
        for (std::size_t word = start; word < end;) {
            const std::size_t next = std::min(text.find(' ', word), end);
            std::string piece      = text.substr(word, next - word);
            word                   = next + 1;
            if (piece.empty()) {
                continue;
            }
            const std::string longer = line.empty() ? piece : line + " " + piece;
            if (fits(longer)) {
                line = longer;
                continue;
            }
            if (!line.empty()) {
                lines.push_back(std::move(line));
            }
            while (!fits(piece)) {
                std::size_t size = piece.size();
                while (size > 1 && !fits(common::shortened(piece, size))) {
                    --size;
                }
                std::string part = common::shortened(piece, size);
                if (part.empty()) {
                    break;
                }
                piece.erase(0, part.size());
                lines.push_back(std::move(part));
            }
            line = std::move(piece);
        }
        lines.push_back(std::move(line));
        start = end + 1;
    }
    while (!lines.empty() && lines.back().empty()) {
        lines.pop_back();
    }
    return lines;
}

std::string fitPlainText(lgfx::LGFX_Sprite& canvas, const void* font, const std::string& text, int width)
{
    const auto* gfx_font = static_cast<const lgfx::LVGLFont*>(font);
    std::string fitted   = text;
    for (std::size_t size = text.size(); size > 0 && canvas.textWidth(fitted.c_str(), gfx_font) > width;) {
        fitted = common::shortened(text, --size) + "...";
    }
    return fitted;
}

TextView::TextView(const ListTheme& theme) : _theme(theme)
{
    _scroll.springOptions().visualDuration = 0.38F;
    _scroll.springOptions().bounce         = 0.1F;
    _scroll.teleport(0.0F);
}

void TextView::show(std::string header, const std::string& text, std::string hint)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    _header = std::move(header);
    _hint   = std::move(hint);
    _lines  = wrapText(canvas, &TextFont, text, TextWidth);
    _first  = 0;
    _scroll.teleport(0.0F);
    _dirty = true;
}

void TextView::setHint(std::string hint)
{
    _dirty = _dirty || hint != _hint;
    _hint  = std::move(hint);
}

int TextView::lastFirst() const
{
    return std::max(0, static_cast<int>(_lines.size()) - ShownLines);
}

bool TextView::handleInput(input::KeyEvent event)
{
    using input::KeyEvent;
    const bool next     = event == KeyEvent::Next || event == KeyEvent::NextRepeat;
    const bool previous = event == KeyEvent::Previous || event == KeyEvent::PreviousRepeat;
    if (!next && !previous) {
        return false;
    }
    const bool repeated = event == KeyEvent::NextRepeat || event == KeyEvent::PreviousRepeat;
    const int step      = repeated ? 1 : ShownLines - 2;
    const int first     = std::clamp(_first + (next ? step : -step), 0, lastFirst());
    if (first == _first) {
        if (!repeated) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
        return false;
    }
    if (!repeated) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
    }
    _first = first;
    _scroll.move(static_cast<float>(_first * LinePitch));
    return true;
}

void TextView::update(std::uint32_t now)
{
    _scroll.update(static_cast<float>(now) / 1000.0F);
    const bool moving = !_scroll.done();
    if (moving || _dirty) {
        _dirty = moving;
        draw();
        getToastManager().draw(GetHAL().gfxCanvas(), _theme.background);
        GetHAL().presentGfx();
    }
}

void TextView::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(_theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&HeaderFont);
    canvas.setTextColor(_theme.secondary);
    canvas.setBaseColor(_theme.background);
    canvas.drawString(_hint.c_str(), ScreenSize / 2, 221);
    canvas.setFont(&TextFont);
    canvas.drawString(fitPlainText(canvas, &TextFont, _header, CardWidth - 8).c_str(), ScreenSize / 2, 22);

    gfx::fillSmoothRoundRect(canvas, CardX, CardY, CardWidth, CardHeight, CardRadius, _theme.surface);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.setFont(&TextFont);
    canvas.setTextColor(_theme.text);
    canvas.setBaseColor(_theme.surface);
    canvas.setClipRect(CardX, TextY, CardWidth, ShownLines * LinePitch);
    const int scroll = static_cast<int>(std::lround(_scroll.directValue()));
    for (std::size_t index = 0; index < _lines.size(); ++index) {
        const int y = TextY + static_cast<int>(index) * LinePitch - scroll;
        if (y > CardY - LinePitch && y < CardY + CardHeight) {
            canvas.drawString(_lines[index].c_str(), TextX, y + LinePitch / 2);
        }
    }
    canvas.clearClipRect();

    if (const int last = lastFirst(); last > 0) {
        constexpr int Height = CardHeight - 28;
        const int length     = std::max(16, Height * ShownLines / static_cast<int>(_lines.size()));
        const float position =
            std::clamp(static_cast<float>(scroll) / static_cast<float>(last * LinePitch), 0.0F, 1.0F);
        gfx::fillSmoothRoundRect(canvas, BarX, CardY + 14, 4, Height, 2, _theme.track);
        gfx::fillSmoothRoundRect(canvas, BarX,
                                 CardY + 14 + static_cast<int>(position * static_cast<float>(Height - length)), 4,
                                 length, 2, _theme.accent);
    }
}

}  // namespace view
