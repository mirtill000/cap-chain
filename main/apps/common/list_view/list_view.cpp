/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "list_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/text_view/text_view.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int ScreenSize            = 240;
constexpr std::uint32_t BusyFrameMs = 33;
constexpr int HeaderHeight          = 42;
constexpr int RowX                  = 11;
constexpr int RowWidth              = 218;
constexpr int RowHeight             = 56;
constexpr int RowPitch              = 68;
constexpr int RowRadius             = 16;
constexpr int SelectorInset         = 4;
constexpr int TextInset             = 14;
constexpr int BarsWidth             = 27;
constexpr int BottomMargin          = 16;
constexpr int MarkRadius            = 11;

const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont MarkedFont{&font_noto_sans_semibold_18};
const lgfx::LVGLFont SubtitleFont{&font_noto_sans_semibold_14};

int rowY(std::size_t index)
{
    return HeaderHeight + static_cast<int>(index) * RowPitch;
}

void configureSpring(uitk::AnimateValue& animation, float visualDuration, float bounce)
{
    auto& options          = animation.springOptions();
    options.visualDuration = visualDuration;
    options.bounce         = bounce;
}

void drawMark(lgfx::LGFX_Sprite& canvas, int x, int y, bool done, const view::ListTheme& theme)
{
    gfx::fillSmoothCircle(canvas, x, y, MarkRadius, done ? theme.accent : theme.track);
    if (done) {
        gfx::drawWideLine(canvas, x - 5, y, x - 1, y + 4, 1.5F, theme.surface);
        gfx::drawWideLine(canvas, x - 1, y + 4, x + 5, y - 4, 1.5F, theme.surface);
    } else {
        gfx::fillSmoothCircle(canvas, x, y, MarkRadius - 3, theme.surface);
    }
}

}  // namespace

namespace view {

ListView::ListView(const ListTheme& theme) : _theme(theme)
{
    configureSpring(_selector_y, 0.38F, 0.24F);
    configureSpring(_camera_y, 0.55F, 0.16F);
    _selector_y.teleport(static_cast<float>(rowY(0)));
    _camera_y.teleport(0.0F);
}

void ListView::setHeader(std::string header, bool busy)
{
    _dirty  = _dirty || header != _header || busy != _busy;
    _header = std::move(header);
    _busy   = busy;
}

void ListView::setMessage(std::string message)
{
    _dirty   = _dirty || message != _message;
    _message = std::move(message);
}

void ListView::setRows(std::vector<ListRow> rows)
{
    if (rows == _rows) {
        return;
    }
    _rows  = std::move(rows);
    _dirty = true;
    if (!_rows.empty() && _selected >= _rows.size()) {
        _selected = _rows.size() - 1;
        moveCamera();
    } else if (_rows.empty()) {
        _selected = 0;
        moveCamera();
    }
}

bool ListView::handleInput(input::KeyEvent event)
{
    using input::KeyEvent;
    const bool repeated = event == KeyEvent::PreviousRepeat || event == KeyEvent::NextRepeat;
    const bool next     = event == KeyEvent::Next || event == KeyEvent::NextRepeat;
    if (_rows.empty() || (!repeated && !next && event != KeyEvent::Previous)) {
        return false;
    }
    const std::size_t last = _rows.size() - 1;
    const std::size_t edge = next ? last : 0;
    if (_selected == edge) {
        // Holding a button stops at the end; pressing it again goes around.
        if (repeated || last == 0) {
            if (!repeated) {
                audio::play_ui_sfx(audio::UiSfx::Boundary);
            }
            return false;
        }
        _selected = next ? 0 : last;
    } else {
        _selected += next ? 1 : -1;
    }
    audio::play_ui_sfx(audio::UiSfx::Navigate);
    moveCamera();
    return true;
}

void ListView::select(std::size_t index)
{
    if (index >= _rows.size()) {
        return;
    }
    _selected = index;
    moveCamera();
    _selector_y.teleport(_selector_y.end);
    _camera_y.teleport(_camera_y.end);
    _dirty = true;
}

void ListView::moveCamera()
{
    const int y = rowY(_selected);
    _selector_y.move(static_cast<float>(y));
    float camera = _camera_y.end;
    camera       = std::min(camera, static_cast<float>(y - HeaderHeight));
    camera       = std::max(camera, static_cast<float>(y + RowHeight + BottomMargin - ScreenSize));
    _camera_y.move(std::max(0.0F, camera));
}

void ListView::update(std::uint32_t now)
{
    _selector_y.update(static_cast<float>(now) / 1000.0F);
    _camera_y.update(static_cast<float>(now) / 1000.0F);
    const bool moving = !_selector_y.done() || !_camera_y.done();
    // The dot of a search alone does not need more pictures than this.
    if (moving || _dirty || (_busy && now - _drawn_at >= BusyFrameMs)) {
        _dirty    = moving;
        _drawn_at = now;
        draw(now);
        getToastManager().draw(GetHAL().gfxCanvas(), _theme.background);
        GetHAL().presentGfx();
    }
}

void ListView::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(_theme.background);
    canvas.setTextSize(1);

    const int camera = static_cast<int>(std::lround(_camera_y.directValue()));
    if (_rows.empty()) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_center);
        canvas.setFont(&TitleFont);
        canvas.setTextColor(_theme.text);
        canvas.setBaseColor(_theme.background);
        canvas.drawString(_message.c_str(), ScreenSize / 2, ScreenSize / 2);
    } else {
        const int selector_y = static_cast<int>(std::lround(_selector_y.directValue())) - camera;
        gfx::fillSmoothRoundRect(canvas, RowX - SelectorInset, selector_y - SelectorInset, RowWidth + SelectorInset * 2,
                                 RowHeight + SelectorInset * 2, RowRadius + SelectorInset, _theme.accent);
        for (std::size_t index = 0; index < _rows.size(); ++index) {
            const int y = rowY(index) - camera;
            if (y < ScreenSize && y + RowHeight > 0) {
                drawRow(canvas, _rows[index], y);
            }
        }
    }

    const int header_y = 24 - camera;
    if (header_y > -12) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_left);
        canvas.setFont(&HeaderFont);
        canvas.setTextColor(_theme.secondary);
        canvas.setBaseColor(_theme.background);
        canvas.drawString(_header.c_str(), 20, header_y - 2);
        if (_busy) {
            drawBusyDot(canvas, 214, header_y, now, _theme.accent, _theme.background);
        }
    }
}

void ListView::drawRow(lgfx::LGFX_Sprite& canvas, const ListRow& row, int y) const
{
    gfx::fillSmoothRoundRect(canvas, RowX, y, RowWidth, RowHeight, RowRadius, _theme.surface);
    if (row.mark != ListMark::None) {
        const bool done      = row.mark == ListMark::Done;
        constexpr int Middle = RowHeight / 2;
        constexpr int TitleX = RowX + TextInset + MarkRadius * 2 + 10;
        drawMark(canvas, RowX + TextInset + MarkRadius, y + Middle, done, _theme);
        canvas.setTextDatum(lgfx::textdatum_t::middle_left);
        canvas.setBaseColor(_theme.surface);
        canvas.setFont(&MarkedFont);
        canvas.setTextColor(done ? _theme.secondary : _theme.text);
        // This font has the accents.
        const std::string title = fitPlainText(canvas, &MarkedFont, row.title, RowX + RowWidth - TextInset - TitleX);
        canvas.drawString(title.c_str(), TitleX, y + Middle + 1);
        return;
    }
    const int text_width = RowWidth - TextInset * 2 - (row.bars >= 0 ? TextInset + BarsWidth : 0);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.setBaseColor(_theme.surface);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(_theme.text);
    canvas.drawString(fitText(canvas, &TitleFont, row.title, text_width).c_str(), RowX + TextInset,
                      y + (row.subtitle.empty() ? RowHeight / 2 : 19));
    canvas.setFont(&SubtitleFont);
    canvas.setTextColor(_theme.secondary);
    canvas.drawString(fitText(canvas, &SubtitleFont, row.subtitle, text_width).c_str(), RowX + TextInset, y + 40);
    if (row.bars >= 0) {
        drawSignalBars(canvas, RowX + RowWidth - TextInset - BarsWidth, y + 39, row.bars, _theme.accent, _theme.track);
    }
}

std::string asciiText(std::string_view text)
{
    // U+00C0 to U+00FF.
    constexpr std::string_view Latin = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string ascii;
    for (std::size_t index = 0; index < text.size(); ++index) {
        const auto byte = static_cast<unsigned char>(text[index]);
        const auto next = index + 1 < text.size() ? static_cast<unsigned char>(text[index + 1]) : 0U;
        if (byte >= 0x20 && byte <= 0x7E) {
            ascii += text[index];
        } else if (byte == 0xC3 && next >= 0x80 && next <= 0xBF) {
            ascii += Latin[next - 0x80];
        } else if ((byte & 0xC0U) != 0x80U) {
            // One mark for each UTF-8 character.
            ascii += '?';
        }
    }
    return ascii;
}

std::string fitText(lgfx::LGFX_Sprite& canvas, const void* font, std::string_view text, int width)
{
    const auto* gfx_font = static_cast<const lgfx::LVGLFont*>(font);
    std::string ascii    = asciiText(text);
    if (canvas.textWidth(ascii.c_str(), gfx_font) <= width) {
        return ascii;
    }
    while (!ascii.empty() && canvas.textWidth((ascii + "...").c_str(), gfx_font) > width) {
        ascii.pop_back();
    }
    return ascii + "...";
}

void drawSignalBars(lgfx::LGFX_Sprite& canvas, int x, int bottom, int bars, std::uint32_t on, std::uint32_t off)
{
    for (int bar = 0; bar < 4; ++bar) {
        const int height = 7 + bar * 5;
        gfx::fillSmoothRoundRect(canvas, x + bar * 7, bottom - height, 5, height, 2, bar < bars ? on : off);
    }
}

void drawBusyDot(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t now, std::uint32_t color,
                 std::uint32_t background)
{
    const float wave = 0.5F + 0.5F * std::sin(static_cast<float>(now % 1200U) / 1200.0F * 6.2831853F);
    const auto halo =
        uitk::color::blend_in_opacity(uitk::color::Rgb_t(color), uitk::color::Rgb_t(background), 0.35F).toHex();
    gfx::fillSmoothCircle(canvas, x, y, 5 + static_cast<int>(std::lround(wave * 4.0F)), halo);
    gfx::fillSmoothCircle(canvas, x, y, 5, color);
}

int signalBars(int rssi)
{
    return rssi >= -55 ? 4 : (rssi >= -67 ? 3 : (rssi >= -78 ? 2 : 1));
}

}  // namespace view
