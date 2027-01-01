/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_spectrum.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using motion_game::write;

namespace {

constexpr int Middle                    = 120;
constexpr std::uint32_t FrameMs         = 33;
constexpr std::uint32_t BackgroundColor = 0xD6D0F5;
constexpr std::uint32_t SurfaceColor    = 0xF8F6FF;
constexpr std::uint32_t TextColor       = 0x4A3F8C;
constexpr std::uint32_t SecondaryColor  = 0x7F75BC;
constexpr std::uint32_t PeakColor       = 0x8E80DA;
constexpr int PanelX                    = 12;
constexpr int PanelY                    = 48;
constexpr int PanelWidth                = 216;
constexpr int PanelHeight               = 138;
constexpr int BarsBottom                = PanelY + PanelHeight - 10;
constexpr int BarsHeight                = PanelHeight - 22;

// From the low notes to the high ones.
constexpr std::array<std::uint32_t, 6> BarColors = {0xF2A09A, 0xF6BE85, 0xF3D67C, 0xA5D9A0, 0x8CC9E8, 0xB4A3EC};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};

}  // namespace

AppSpectrum::AppSpectrum() : _theme_color(BackgroundColor)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Spectrum";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_spectrum);
    app_info.userData = &_theme_color;
}

void AppSpectrum::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppSpectrum::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _samples.assign(spectrum::WindowSize, 0);
    _analyzer  = std::make_unique<spectrum::Analyzer>(GetHAL().getAudioSampleRate());
    _bars      = {};
    _peaks     = {};
    _strongest = 0.0F;
    _still     = false;
    _drawn_at  = 0;
    _failed    = !GetHAL().startSoundMeter();
}

void AppSpectrum::onRunning()
{
    screen_off::stayOn();
    // The speaker is off: an alarm closes the app to ring.
    alarms::service().hold();
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home || alarms::service().waiting()) {
        // The speaker is off until the microphone is.
        GetHAL().stopSoundMeter();
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        _wave = !_wave;
    } else if (event == input::KeyEvent::OkPressed) {
        _still = !_still;
    }
    if (now - _drawn_at < FrameMs) {
        return;
    }
    const float seconds = std::min(static_cast<float>(now - _drawn_at) / 1000.0F, 0.1F);
    _drawn_at           = now;
    if (!_failed && !_still && GetHAL().recentSound(_samples.data(), _samples.size())) {
        _analyzer->analyze(_samples.data());
        _strongest = _analyzer->strongest();
        for (std::size_t band = 0; band < _bars.size(); ++band) {
            // Up at once, down slowly.
            _bars[band]  = std::max(_analyzer->bands()[band], _bars[band] - 2.2F * seconds);
            _peaks[band] = std::max(_bars[band], _peaks[band] - 0.35F * seconds);
        }
    }
    draw(now);
    GetHAL().presentGfx();
}

void AppSpectrum::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    GetHAL().stopSoundMeter();
    _analyzer.reset();
    std::vector<std::int16_t>().swap(_samples);
}

void AppSpectrum::drawBars(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Step  = 9;
    constexpr int Width = 7;
    constexpr int Count = static_cast<int>(spectrum::BandCount);
    constexpr int Left  = Middle - (Count * Step - (Step - Width)) / 2;
    for (int band = 0; band < Count; ++band) {
        const auto index = static_cast<std::size_t>(band);
        const int x      = Left + band * Step;
        const auto color = BarColors[index * BarColors.size() / _bars.size()];
        const int height = std::max(Width, static_cast<int>(_bars[index] * BarsHeight));
        const int peak   = std::max(Width, static_cast<int>(_peaks[index] * BarsHeight));
        canvas.fillRoundRect(x, BarsBottom - height, Width, height, 3, color);
        if (peak > height + 3) {
            canvas.fillRect(x, BarsBottom - peak, Width, 3, PeakColor);
        }
    }
}

void AppSpectrum::drawWave(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Width = PanelWidth - 16;
    constexpr int Y     = PanelY + PanelHeight / 2;
    constexpr int Half  = PanelHeight / 2 - 12;
    // It starts where the sound rises, to stand still.
    std::size_t start = 0;
    for (std::size_t index = 1; index + 2 * Width < _samples.size(); ++index) {
        if (_samples[index - 1] < 0 && _samples[index] >= 0) {
            start = index;
            break;
        }
    }
    int loudest = 400;
    for (const auto sample : _samples) {
        loudest = std::max(loudest, std::abs(static_cast<int>(sample)));
    }
    int last = Y;
    for (int column = 0; column < Width; column += 2) {
        const int sample = _samples[start + static_cast<std::size_t>(column) * 2];
        const int y      = Y - sample * Half / loudest;
        if (column > 0) {
            gfx::drawWideLine(canvas, PanelX + 6 + column, last, PanelX + 8 + column, y, 1.6F, PeakColor);
        }
        last = y;
    }
}

void AppSpectrum::draw(std::uint32_t)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(BackgroundColor);
    char text[24] = "Listening";
    if (_failed) {
        std::snprintf(text, sizeof(text), "No microphone");
    } else if (_strongest >= 1000.0F) {
        std::snprintf(text, sizeof(text), "%.2f kHz", static_cast<double>(_strongest / 1000.0F));
    } else if (_strongest > 0.0F) {
        std::snprintf(text, sizeof(text), "%.0f Hz", static_cast<double>(_strongest));
    }
    write(canvas, text, Middle, 26, TitleFont, TextColor, BackgroundColor);
    gfx::fillSmoothRoundRect(canvas, PanelX, PanelY, PanelWidth, PanelHeight, 20, SurfaceColor);
    if (_wave) {
        drawWave(canvas);
        write(canvas, "Wave", Middle, 200, SmallFont, SecondaryColor, BackgroundColor);
    } else {
        drawBars(canvas);
        write(canvas, "60 Hz", PanelX + 8, 200, SmallFont, SecondaryColor, BackgroundColor,
              lgfx::textdatum_t::middle_left);
        write(canvas, "10 kHz", PanelX + PanelWidth - 8, 200, SmallFont, SecondaryColor, BackgroundColor,
              lgfx::textdatum_t::middle_right);
    }
    write(canvas, _still ? "OK to go on" : "OK to hold", Middle, 223, SmallFont, TextColor, BackgroundColor);
}
