/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ir_analyzer.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cstdio>
#include <mooncake_log.h>
#include <string>
#include <utility>
#include <vector>

using ir_analyzer::Analysis;
using ir_analyzer::Theme;

namespace {

constexpr std::uint32_t FrameMs      = 50;
constexpr std::uint32_t ListenMs     = 10000;
constexpr std::size_t MaximumEntries = 12;

constexpr int CenterX    = 120;
constexpr int CardX      = 11;
constexpr int CardWidth  = 218;
constexpr int WaveY      = 98;
constexpr int WaveHeight = 44;
constexpr int RowsY      = 150;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont NameFont{&font_noto_sans_semibold_24};

std::string hex(std::uint32_t value)
{
    char text[12] = {};
    std::snprintf(text, sizeof(text), value > 0xFFFFU ? "%08lX" : (value > 0xFFU ? "%04lX" : "%02lX"),
                  static_cast<unsigned long>(value));
    return text;
}

std::string lengths(const std::vector<std::uint32_t>& values)
{
    std::string text;
    for (const std::uint32_t value : values) {
        text += (text.empty() ? "" : " / ") + std::to_string(value);
    }
    return text.empty() ? "-" : text;
}

std::string titleOf(const Analysis& analysis)
{
    if (analysis.message) {
        return analysis.message->protocol;
    }
    return analysis.repeat ? "NEC repeat" : "Unknown";
}

std::string subtitleOf(const Analysis& analysis)
{
    if (analysis.message) {
        const bool wide = analysis.message->address > 0xFFFFU;
        return (wide ? "Addr " : "Address ") + hex(analysis.message->address) + (wide ? ", cmd " : ", command ") +
               hex(analysis.message->command);
    }
    return analysis.repeat ? "The button is held" : "Timings only";
}

}  // namespace

AppIrAnalyzer::AppIrAnalyzer()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "IR Analyzer";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_ir_analyzer);
    app_info.userData = &_theme_color;
}

void AppIrAnalyzer::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppIrAnalyzer::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _entries.clear();
    _shown     = 0;
    _count     = 0;
    _listening = false;
    _drawn_at  = GetHAL().millis() - FrameMs;
    _ready     = GetHAL().setIrPowerEnabled(true) && GetHAL().beginIrRaw();
    if (!_ready) {
        mclog::tagError(getAppInfo().name, "infrared is not available");
    }
}

void AppIrAnalyzer::onRunning()
{
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    const std::size_t before = _shown;
    if ((event == input::KeyEvent::Previous || event == input::KeyEvent::PreviousRepeat) && _shown > 0) {
        --_shown;
    } else if ((event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat) &&
               _shown + 1 < _entries.size()) {
        ++_shown;
    }
    if (_shown != before) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
    } else if (event == input::KeyEvent::Previous || event == input::KeyEvent::Next) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
    if (_ready) {
        listen();
    }

    const std::uint32_t now = GetHAL().millis();
    if (now - _drawn_at >= FrameMs || event != input::KeyEvent::None) {
        _drawn_at = now;
        draw(now);
        GetHAL().presentGfx();
    }
}

void AppIrAnalyzer::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    GetHAL().cancelIrRawCapture();
    GetHAL().endIrRaw();
    GetHAL().setIrPowerEnabled(false);
    std::deque<Entry>().swap(_entries);
}

void AppIrAnalyzer::listen()
{
    if (!_listening) {
        _listening = GetHAL().startIrRawCapture(ListenMs);
        return;
    }
    IrRawSignal signal;
    const auto result = GetHAL().pollIrRawCapture(signal);
    if (result == IrRawCaptureResult::Pending) {
        return;
    }
    _listening = false;
    if (result != IrRawCaptureResult::Success) {
        return;
    }
    Entry entry;
    entry.analysis = ir_analyzer::analyze(signal);
    entry.signal   = std::move(signal);
    entry.number   = ++_count;
    _entries.push_front(std::move(entry));
    if (_entries.size() > MaximumEntries) {
        _entries.pop_back();
    }
    // An older signal stays on the screen.
    if (_shown > 0) {
        _shown = std::min(_shown + 1, _entries.size() - 1);
    }
}

void AppIrAnalyzer::draw(std::uint32_t now) const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setTextColor(Theme.text);
    if (!_ready || _entries.empty()) {
        canvas.setFont(&TitleFont);
        canvas.drawString(_ready ? "Press a remote button" : "Infrared not available", CenterX, 104);
        if (_ready) {
            canvas.setFont(&TextFont);
            canvas.setTextColor(Theme.secondary);
            canvas.drawString("Point it at this device", CenterX, 138);
            ::view::drawBusyDot(canvas, 220, 24, now, Theme.accent, Theme.background);
        }
        return;
    }
    ::view::drawBusyDot(canvas, 220, 22, now, Theme.accent, Theme.background);
    drawEntry(_entries[_shown]);
}

void AppIrAnalyzer::drawEntry(const Entry& entry) const
{
    const auto& analysis = entry.analysis;
    auto& canvas         = GetHAL().gfxCanvas();
    canvas.setFont(&TextFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(("Signal " + std::to_string(entry.number)).c_str(), CenterX, 20);
    canvas.drawString(subtitleOf(analysis).c_str(), CenterX, 80);
    canvas.setFont(&NameFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(titleOf(analysis).c_str(), CenterX, 51);
    drawWave(entry.signal);

    char length[32] = {};
    std::snprintf(length, sizeof(length), "%.1f ms", static_cast<double>(analysis.totalUs) / 1000.0);
    const std::pair<const char*, std::string> rows[] = {
        {"Start", lengths({analysis.leadMark, analysis.leadSpace}) + " us"},
        {"Marks", lengths(analysis.marks) + " us"},
        {"Spaces", lengths(analysis.spaces) + " us"},
        {"Length", length + (analysis.frames > 1 ? ", " + std::to_string(analysis.frames) + " parts" : "")},
    };
    gfx::fillSmoothRoundRect(canvas, CardX, RowsY, CardWidth, 82, 16, Theme.surface);
    canvas.setBaseColor(Theme.surface);
    canvas.setFont(&SmallFont);
    int y = RowsY + 13;
    for (const auto& [label, value] : rows) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_left);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString(label, CardX + 14, y);
        canvas.setTextDatum(lgfx::textdatum_t::middle_right);
        canvas.setTextColor(Theme.text);
        canvas.drawString(value.c_str(), CardX + CardWidth - 14, y);
        y += 19;
    }
}

void AppIrAnalyzer::drawWave(const IrRawSignal& signal) const
{
    constexpr int Left  = CardX + 12;
    constexpr int Width = CardWidth - 24;
    auto& canvas        = GetHAL().gfxCanvas();
    gfx::fillSmoothRoundRect(canvas, CardX, WaveY, CardWidth, WaveHeight, 14, Theme.surface);
    std::uint64_t total = 0;
    for (const auto& pulse : signal.pulses) {
        total += pulse.durationUs;
    }
    if (total == 0) {
        return;
    }
    canvas.fillRect(Left, WaveY + WaveHeight - 11, Width, 2, Theme.accent);
    std::uint64_t start = 0;
    for (const auto& pulse : signal.pulses) {
        const int x = Left + static_cast<int>(start * Width / total);
        start += pulse.durationUs;
        if (pulse.high) {
            const int end = Left + static_cast<int>(start * Width / total);
            canvas.fillRect(x, WaveY + 9, std::max(1, end - x), WaveHeight - 18, Theme.accent);
        }
    }
}
