/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_stopwatch.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using motion_game::write;

namespace {

constexpr int Middle                    = 120;
constexpr std::uint32_t BackgroundColor = 0xBFE6D5;
constexpr std::uint32_t SurfaceColor    = 0xF4FCF8;
constexpr std::uint32_t TextColor       = 0x1F6150;
constexpr std::uint32_t SecondaryColor  = 0x57917F;
constexpr std::uint32_t FastColor       = 0x2FA36B;
constexpr std::uint32_t SlowColor       = 0xD9705F;
constexpr std::size_t ShownLaps         = 3;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont LapFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont PartFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont TimeFont{&font_noto_sans_semibold_64};

// Hours take the place of the hundredths.
void format(std::uint32_t milliseconds, char (&time)[16], char (&part)[8])
{
    const auto seconds = static_cast<unsigned>(milliseconds / 1000U);
    if (seconds < 3600U) {
        std::snprintf(time, sizeof(time), "%02u:%02u", seconds / 60U, seconds % 60U);
        std::snprintf(part, sizeof(part), ".%02u", static_cast<unsigned>(milliseconds / 10U % 100U));
    } else {
        std::snprintf(time, sizeof(time), "%u:%02u", seconds / 3600U % 100U, seconds / 60U % 60U);
        std::snprintf(part, sizeof(part), ":%02u", seconds % 60U);
    }
}

}  // namespace

AppStopwatch::AppStopwatch() : _theme_color(BackgroundColor)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Stopwatch";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_stopwatch);
    app_info.userData = &_theme_color;
}

void AppStopwatch::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppStopwatch::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _dirty       = true;
}

void AppStopwatch::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        _stopwatch.toggle(now);
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    } else if (event == input::KeyEvent::Next) {
        audio::play_ui_sfx(_stopwatch.lap(now) ? audio::UiSfx::Navigate : audio::UiSfx::Boundary);
    } else if (event == input::KeyEvent::Previous) {
        audio::play_ui_sfx(_stopwatch.reset() ? audio::UiSfx::Back : audio::UiSfx::Boundary);
    }
    if (_stopwatch.running()) {
        screen_off::stayOn();
    }
    if (_dirty || _stopwatch.running() || event != input::KeyEvent::None) {
        _dirty = false;
        draw(now);
        GetHAL().presentGfx();
    }
}

void AppStopwatch::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
}

void AppStopwatch::draw(std::uint32_t now) const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(BackgroundColor);
    const bool running = _stopwatch.running();
    char time[16]      = {};
    char part[8]       = {};
    format(_stopwatch.elapsed(now), time, part);
    // Digits have the same width: the text does not move while it counts.
    write(canvas, time, 14, 56, TimeFont, TextColor, BackgroundColor, lgfx::textdatum_t::middle_left);
    write(canvas, part, 226, 66, PartFont, SecondaryColor, BackgroundColor, lgfx::textdatum_t::middle_right);

    gfx::fillSmoothRoundRect(canvas, 16, 100, 208, 100, 22, SurfaceColor);
    const std::size_t laps = _stopwatch.laps();
    const auto row         = [&](int line, std::size_t number, std::uint32_t lap, std::uint32_t color) {
        const int y = 117 + 22 * line;
        format(lap, time, part);
        write(canvas, ("Lap " + std::to_string(number)).c_str(), 34, y, SmallFont, SecondaryColor, SurfaceColor,
                      lgfx::textdatum_t::middle_left);
        write(canvas, (std::string(time) + part).c_str(), 206, y, LapFont, color, SurfaceColor,
                      lgfx::textdatum_t::middle_right);
    };
    if (laps == 0) {
        write(canvas, "NEXT for a lap", Middle, 140, SmallFont, SecondaryColor, SurfaceColor);
        write(canvas, "PREV to reset", Middle, 162, SmallFont, SecondaryColor, SurfaceColor);
    } else {
        row(0, laps + 1, _stopwatch.currentLap(now), TextColor);
        const std::size_t shown = std::min(laps, ShownLaps);
        for (std::size_t line = 0; line < shown; ++line) {
            const std::size_t index = laps - 1 - line;
            const auto color        = laps < 2                         ? TextColor
                                      : index == _stopwatch.shortest() ? FastColor
                                      : index == _stopwatch.longest()  ? SlowColor
                                                                       : TextColor;
            row(static_cast<int>(line) + 1, index + 1, _stopwatch.lapTime(index), color);
        }
    }
    write(canvas, running ? "OK to stop" : "OK to start", Middle, 220, SmallFont, TextColor, BackgroundColor);
}
