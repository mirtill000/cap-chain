/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_wifi_signal.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cstddef>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using wifi_signal::Theme;

namespace {

constexpr std::uint32_t SampleMs  = 1000;
constexpr std::uint32_t FrameMs   = 33;
constexpr std::size_t SampleCount = 60;

constexpr int CardX       = 11;
constexpr int CardY       = 124;
constexpr int CardWidth   = 218;
constexpr int CardHeight  = 105;
constexpr int GraphX      = 21;
constexpr int GraphWidth  = 198;
constexpr int GraphTop    = 136;
constexpr int GraphHeight = 62;
constexpr int WeakRssi    = -95;
constexpr int StrongRssi  = -35;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};

const char* quality(int rssi)
{
    constexpr const char* Names[] = {"Very weak", "Weak", "Fair", "Good", "Excellent"};
    return Names[std::clamp(::view::signalBars(rssi), 0, 4)];
}

int graphY(int rssi)
{
    const int level = std::clamp(rssi, WeakRssi, StrongRssi) - WeakRssi;
    return GraphTop + GraphHeight - level * GraphHeight / (StrongRssi - WeakRssi);
}

}  // namespace

AppWifiSignal::AppWifiSignal()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Wi-Fi Signal";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_wifi_signal);
    app_info.userData = &_theme_color;
}

void AppWifiSignal::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWifiSignal::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _samples.clear();
    _drawn_at = GetHAL().millis() - FrameMs;
    _connection.start();
}

void AppWifiSignal::onRunning()
{
    using State      = common::Connection::State;
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    const State state = _connection.update();
    if (state == State::Connected) {
        // It is read while walking.
        screen_off::stayOn();
    }
    if (event == input::KeyEvent::OkPressed && (state == State::Failed || state == State::NotSetUp)) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _samples.clear();
        _connection.start();
    }

    const std::uint32_t now = GetHAL().millis();
    if (state == State::Connected && (_samples.empty() || now - _sampled_at >= SampleMs)) {
        const int rssi = GetHAL().getWifiStatus().rssi;
        // Zero until the first measure.
        if (rssi < 0) {
            _sampled_at = now;
            _samples.push_back(rssi);
            if (_samples.size() > SampleCount) {
                _samples.pop_front();
            }
        }
    }
    if (now - _drawn_at >= FrameMs || event != input::KeyEvent::None) {
        _drawn_at = now;
        draw(now);
        GetHAL().presentGfx();
    }
}

void AppWifiSignal::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _connection.stop();
    _samples.clear();
}

void AppWifiSignal::draw(std::uint32_t now)
{
    using State       = common::Connection::State;
    const State state = _connection.state();
    auto& canvas      = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setTextColor(Theme.text);
    if (state != State::Connected || _samples.empty()) {
        const bool stopped = state == State::Failed || state == State::NotSetUp;
        canvas.setFont(&TitleFont);
        canvas.drawString(_connection.message(), 120, stopped ? 104 : 120);
        if (stopped) {
            canvas.setFont(&HeaderFont);
            canvas.setTextColor(Theme.secondary);
            canvas.drawString("OK to retry", 120, 138);
        }
        return;
    }

    const int rssi = _samples.back();
    canvas.setFont(&HeaderFont);
    canvas.setTextColor(Theme.secondary);
    const std::string name = GetHAL().getWifiStatus().ssid;
    canvas.drawString(::view::fitText(canvas, &HeaderFont, name.empty() ? "Wi-Fi" : name, 170).c_str(), 120, 22);
    ::view::drawBusyDot(canvas, 214, 24, now, Theme.accent, Theme.background);
    canvas.setFont(&ValueFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString((std::to_string(rssi) + " dBm").c_str(), 120, 61);
    canvas.setFont(&TitleFont);
    canvas.drawString(quality(rssi), 120, 97);

    gfx::fillSmoothRoundRect(canvas, CardX, CardY, CardWidth, CardHeight, 16, Theme.surface);
    // The newest value is on the right.
    const int pitch_count = static_cast<int>(SampleCount) - 1;
    const int count       = static_cast<int>(_samples.size());
    int last_x            = 0;
    int last_y            = 0;
    for (int index = 0; index < count; ++index) {
        const int x = GraphX + GraphWidth - (count - 1 - index) * GraphWidth / pitch_count;
        const int y = graphY(_samples[static_cast<std::size_t>(index)]);
        if (index > 0) {
            gfx::drawWideLine(canvas, last_x, last_y, x, y, 2, Theme.accent);
        }
        last_x = x;
        last_y = y;
    }
    gfx::fillSmoothCircle(canvas, std::min(last_x, GraphX + GraphWidth - 4), last_y, 5, Theme.text);

    const auto [low, high] = std::minmax_element(_samples.begin(), _samples.end());
    canvas.setBaseColor(Theme.surface);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.secondary);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.drawString("Last minute", CardX + 14, 215);
    canvas.setTextDatum(lgfx::textdatum_t::middle_right);
    canvas.drawString((std::to_string(*low) + " to " + std::to_string(*high)).c_str(), CardX + CardWidth - 14, 215);
}
