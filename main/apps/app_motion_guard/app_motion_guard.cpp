/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_motion_guard.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/common/audio/audio.h>
#include <apps/common/gfx/image.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <mooncake_log.h>

using motion_game::write;
using motion_guard::Alertness;
using motion_guard::State;
using motion_guard::Theme;

namespace {

constexpr char AlertnessKey[]          = "guard_level";
constexpr int Middle                   = 120;
constexpr std::uint32_t FrameMs        = 33;
constexpr std::uint32_t HoldMs         = 2000;
constexpr std::uint32_t SirenMs        = 420;
constexpr int SirenVolume              = 90;
constexpr std::uint32_t AlarmColor     = 0xF4766B;
constexpr std::uint32_t AlarmDarkColor = 0xC94F47;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont NumberFont{&font_noto_sans_semibold_64};

}  // namespace

AppMotionGuard::AppMotionGuard()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Motion Guard";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_motion_guard);
    app_info.userData = &_theme_color;
}

void AppMotionGuard::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppMotionGuard::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");
    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    const std::string saved = GetHAL().loadAppText(AlertnessKey);
    _alertness              = Alertness::Normal;
    for (const auto level : {Alertness::Low, Alertness::High}) {
        if (saved == motion_guard::nameOf(level)) {
            _alertness = level;
        }
    }
    _key_manager = {};
    _guard       = {};
    _shown       = State::Off;
    _held_since.reset();
    _last_alarm.clear();
    _drawn_at = 0;
    _sensor.start();
    // The guard lasts longer on the battery.
    GetHAL().releaseWifi();
}

void AppMotionGuard::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _guard.disarm();
    setLed(false);
    restoreVolume();
    audio::stop();
}

void AppMotionGuard::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    if (!handle(_key_manager.update(), now)) {
        return;
    }
    const bool answers = _sensor.update();
    const auto& force  = _sensor.sample().acceleration;
    // Exactly zero is a sensor without data.
    _still = !answers || (force.x == 0.0F && force.y == 0.0F && force.z == 0.0F);
    if (_guard.state() != State::Off) {
        power_save::keepRunning();
        if (_still && !answers) {
            // It cannot watch: better to say it than to seem armed.
            _guard.disarm();
        } else if (_sensor.seconds() > 0.0F) {
            _guard.step(force, _sensor.seconds());
        }
    }
    if (_guard.state() != _shown) {
        enter(_guard.state(), now);
    }
    if (_shown == State::Alarm) {
        screen_off::stayOn();
        sound(now);
    } else if (_shown == State::Arming) {
        screen_off::stayOn();
        if (const int second = _guard.secondsToArm(); second != _shown_second) {
            _shown_second = second;
            audio::play_tone(660, 0.06F);
        }
    }
    // Nothing to see in the dark: the processor can rest.
    if (!screen_off::isOff() && now - _drawn_at >= FrameMs) {
        _drawn_at = now;
        draw(now);
        GetHAL().presentGfx();
    }
}

bool AppMotionGuard::handle(input::KeyEvent event, std::uint32_t now)
{
    if (_shown == State::Off) {
        switch (event) {
            case input::KeyEvent::Home:
                audio::play_ui_sfx(audio::UiSfx::Back);
                close();
                return false;
            case input::KeyEvent::OkPressed:
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                _last_alarm.clear();
                _guard.arm(_alertness);
                break;
            case input::KeyEvent::Previous:
            case input::KeyEvent::Next:
                changeAlertness(event == input::KeyEvent::Next ? 1 : -1);
                break;
            default:
                break;
        }
        return true;
    }
    if (event == input::KeyEvent::OkPressed) {
        _held_since = now;
    } else if (event == input::KeyEvent::OkReleased) {
        _held_since.reset();
    } else if (event == input::KeyEvent::Home) {
        // Only who knows how can turn it off.
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
    if (held(now) >= 1.0F) {
        _guard.disarm();
    }
    return true;
}

float AppMotionGuard::held(std::uint32_t now) const
{
    return _held_since ? std::min(1.0F, static_cast<float>(now - *_held_since) / static_cast<float>(HoldMs)) : 0.0F;
}

void AppMotionGuard::changeAlertness(int change)
{
    constexpr int Count = static_cast<int>(Alertness::Count);
    _alertness          = static_cast<Alertness>((static_cast<int>(_alertness) + change + Count) % Count);
    GetHAL().saveAppText(AlertnessKey, motion_guard::nameOf(_alertness));
    audio::play_ui_sfx(audio::UiSfx::Navigate);
}

void AppMotionGuard::enter(State state, std::uint32_t now)
{
    auto& hal     = GetHAL();
    _shown        = state;
    _drawn_at     = 0;
    _high         = false;
    _sounded_at   = now - SirenMs;
    _shown_second = 0;
    if (state != State::Alarm) {
        audio::stop();
        setLed(false);
        restoreVolume();
    }
    if (state == State::Alarm) {
        mclog::tagInfo(getAppInfo().name, "moved");
        DateTime time;
        _last_alarm = hal.getDateTime(time) ? alarms::timeText(time.hour, time.minute) : "";
        if (const int volume = hal.getSpeakerVolume(); volume < SirenVolume) {
            hal.setSpeakerVolume(SirenVolume);
            _usual_volume = volume;
        }
    } else if (state == State::Armed) {
        audio::play_tone(990, 0.12F);
    } else if (state == State::Off) {
        _held_since.reset();
        screen_off::stayOn();
        audio::play_ui_sfx(audio::UiSfx::Back);
    }
}

void AppMotionGuard::restoreVolume()
{
    if (_usual_volume) {
        GetHAL().setSpeakerVolume(*_usual_volume);
        _usual_volume.reset();
    }
}

void AppMotionGuard::sound(std::uint32_t now)
{
    if (now - _sounded_at < SirenMs) {
        return;
    }
    _sounded_at = now;
    _high       = !_high;
    audio::play_effect({audio::EffectShape::Square, _high ? 1250.0F : 880.0F, _high ? 1500.0F : 760.0F,
                        static_cast<float>(SirenMs) / 1000.0F, 0.7F});
    setLed(_high);
}

void AppMotionGuard::setLed(bool on)
{
    if (on != _led) {
        _led = on;
        GetHAL().setRgbColor(on ? 255 : 0, 0, 0);
    }
}

void AppMotionGuard::drawTile(int beat) const
{
    auto& canvas   = GetHAL().gfxCanvas();
    const int half = 58 + beat;
    gfx::fillSmoothRoundRect(canvas, Middle - half, 84 - half, half * 2, half * 2, 24, Theme.surface);
    gfx::drawIcon(canvas, image_app_motion_guard, Middle - 50, 34, Theme.surface);
}

void AppMotionGuard::draw(std::uint32_t now) const
{
    auto& canvas           = GetHAL().gfxCanvas();
    const bool alarm       = _shown == State::Alarm;
    const auto background  = alarm ? (_high ? AlarmColor : AlarmDarkColor) : Theme.background;
    const auto strong      = alarm ? 0xFFFFFFU : Theme.text;
    const auto weak        = alarm ? 0xFFE3E0U : Theme.secondary;
    const std::string many = std::to_string(_guard.alarms());
    canvas.setTextSize(1);
    canvas.fillScreen(background);

    if (_shown == State::Off) {
        drawTile(0);
        if (_still) {
            write(canvas, "No motion sensor", Middle, 156, TitleFont, strong, background);
        } else if (!_last_alarm.empty() || _guard.alarms() > 0) {
            write(canvas, (many + (_guard.alarms() == 1 ? " alarm" : " alarms")).c_str(), Middle, 156, TitleFont,
                  AlarmDarkColor, background);
            write(canvas, _last_alarm.empty() ? "OK to start again" : ("The last at " + _last_alarm).c_str(), Middle,
                  186, SmallFont, weak, background);
        } else {
            write(canvas, motion_guard::nameOf(_alertness), Middle, 156, TitleFont, strong, background);
            for (int dot = 0; dot < 3; ++dot) {
                gfx::fillSmoothCircle(canvas, Middle - 16 + dot * 16, 182, 5,
                                      dot <= static_cast<int>(_alertness) ? Theme.accent : Theme.track);
            }
        }
        write(canvas, "OK to start", Middle, 216, SmallFont, weak, background);
        return;
    }
    if (_shown == State::Arming) {
        write(canvas, "Put it down", Middle, 40, TitleFont, strong, background);
        gfx::fillSmoothCircle(canvas, Middle, 118, 54, Theme.surface);
        write(canvas, std::to_string(_guard.secondsToArm()).c_str(), Middle, 118, NumberFont, strong, Theme.surface);
    } else {
        const float wave = std::sin(static_cast<float>(now % 3000U) / 3000.0F * 6.2831853F);
        const int beat   = alarm ? (_high ? 4 : 0) : static_cast<int>(1.5F + 1.5F * wave);
        drawTile(beat);
        write(canvas, alarm ? "Put me back!" : "On guard", Middle, 158, TitleFont, strong, background);
        if (!alarm && _guard.alarms() > 0) {
            write(canvas, (_guard.alarms() == 1 ? "Moved once" : "Moved " + many + " times").c_str(), Middle, 184,
                  SmallFont, AlarmDarkColor, background);
        }
    }
    const float part = held(now);
    if (part > 0.05F) {
        const int width = std::max(12, static_cast<int>(part * 160.0F));
        gfx::fillSmoothRoundRect(canvas, Middle - 80, 210, 160, 12, 6, alarm ? 0xFFB5ADU : Theme.track);
        gfx::fillSmoothRoundRect(canvas, Middle - 80, 210, width, 12, 6, alarm ? 0xFFFFFFU : Theme.accent);
    } else {
        write(canvas, "Hold OK to stop", Middle, 216, SmallFont, weak, background);
    }
}
