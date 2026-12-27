/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_night_clock.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/app_pet/pet_clock.h>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <optional>
#include <string>

using motion_game::write;

namespace {

constexpr int Middle                    = 120;
constexpr char LevelKey[]               = "night_level";
constexpr std::uint32_t LabelMs         = 2500;
constexpr std::uint32_t DrawMs          = 500;
constexpr std::uint32_t LampMs          = 30000;
constexpr int LampBrightness            = 35;
constexpr std::array<int, 5> Levels     = {1, 3, 7, 15, 30};
constexpr std::uint32_t BackgroundColor = 0x4A4470;
constexpr std::uint32_t Night           = 0x000000;
// Red keeps the eyes used to the dark.
constexpr std::uint32_t DigitColor = 0xFF7A4D;
constexpr std::uint32_t SoftColor  = 0xA8502F;
constexpr std::uint32_t LampColor  = 0xFFC078;
constexpr std::uint32_t LampText   = 0x8A5420;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TimeFont{&font_noto_sans_semibold_64};

std::string nextAlarm()
{
    const std::int64_t seconds = pet::secondsNow(-1);
    if (seconds < 0) {
        return {};
    }
    const alarms::Alarm* next = nullptr;
    int soonest               = 24 * 60 + 1;
    for (const auto& alarm : alarms::service().saved().alarms) {
        const auto left = alarms::minutesToRing(alarm, seconds / 60);
        if (left && *left < soonest) {
            soonest = *left;
            next    = &alarm;
        }
    }
    return next == nullptr ? "" : "Alarm " + alarms::timeText(next->hour, next->minute);
}

}  // namespace

AppNightClock::AppNightClock() : _theme_color(BackgroundColor)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Night Clock";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_night_clock);
    app_info.userData = &_theme_color;
}

void AppNightClock::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppNightClock::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    screen_off::stayOn();
    _usual_brightness       = GetHAL().getBackLightBrightness();
    _applied                = 0;
    const std::string saved = GetHAL().loadAppText(LevelKey);
    if (!saved.empty()) {
        _level = static_cast<std::size_t>(std::clamp(std::atoi(saved.c_str()), 0, static_cast<int>(Levels.size()) - 1));
    }
    _lamp       = false;
    _touched_at = GetHAL().millis();
    _dirty      = true;
}

void AppNightClock::onRunning()
{
    screen_off::stayOn();
    screen_off::keepLight();
    const std::uint32_t now = GetHAL().millis();
    // An alarm must be seen: it rings with the usual brightness, then the night comes back.
    if (alarms::service().waiting()) {
        applyBrightness(_usual_brightness);
        _applied = 0;
        _dirty   = true;
        return;
    }
    alarms::service().hold();
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        _lamp       = !_lamp;
        _lamp_since = now;
        _dirty      = true;
    } else if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        const bool brighter = event == input::KeyEvent::Next;
        if (brighter ? _level + 1 < Levels.size() : _level > 0) {
            _level += brighter ? 1 : -1;
            GetHAL().saveAppText(LevelKey, std::to_string(_level));
        }
        _lamp       = false;
        _touched_at = now;
        _dirty      = true;
    }
    if (_lamp && now - _lamp_since >= LampMs) {
        _lamp  = false;
        _dirty = true;
    }
    if (_dirty || now - _drawn_at >= DrawMs) {
        _dirty    = false;
        _drawn_at = now;
        DateTime time;
        const bool valid = GetHAL().getDateTime(time);
        draw(time, valid, now);
        GetHAL().presentGfx();
    }
    // After drawing: the previous picture is never seen with the wrong light.
    applyBrightness(_lamp ? LampBrightness : Levels[_level]);
}

void AppNightClock::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    if (_usual_brightness > 0) {
        applyBrightness(_usual_brightness);
    }
}

void AppNightClock::applyBrightness(int brightness)
{
    if (brightness != _applied && GetHAL().setBackLightBrightness(brightness)) {
        _applied = brightness;
    }
}

void AppNightClock::draw(const DateTime& time, bool valid, std::uint32_t now) const
{
    auto& canvas          = GetHAL().gfxCanvas();
    const auto background = _lamp ? LampColor : Night;
    const auto digits     = _lamp ? LampText : DigitColor;
    const auto soft       = _lamp ? LampText : SoftColor;
    canvas.setTextSize(1);
    canvas.fillScreen(background);
    const bool all_day = GetHAL().deviceSettings().use24HourClock;
    char text[16]      = "--:--";
    if (valid) {
        const int hour = all_day ? time.hour : (time.hour % 12 == 0 ? 12 : time.hour % 12);
        std::snprintf(text, sizeof(text), all_day ? "%02d:%02d" : "%d:%02d", hour, static_cast<int>(time.minute));
    }
    // It moves a little every minute, to use the same pixels less.
    const int shift = valid ? time.minute % 5 * 4 - 8 : 0;
    write(canvas, text, Middle, 102 + shift, TimeFont, digits, background);
    if (valid && !all_day) {
        write(canvas, time.hour < 12 ? "AM" : "PM", Middle, 52 + shift, TextFont, soft, background);
    }
    write(canvas, nextAlarm().c_str(), Middle, 156 + shift, TextFont, soft, background);

    if (now - _touched_at < LabelMs) {
        for (std::size_t index = 0; index < Levels.size(); ++index) {
            canvas.fillSmoothCircle(Middle - 32 + static_cast<int>(index) * 16, 206, 5,
                                    index <= _level ? digits : 0x3A2018U);
        }
    } else if (GetHAL().getPowerSource() == PowerSource::Battery && GetHAL().getBatteryLevel() <= 20) {
        write(canvas, "Battery low", Middle, 206, SmallFont, soft, background);
    }
}
