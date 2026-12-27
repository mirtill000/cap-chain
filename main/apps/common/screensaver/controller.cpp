/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "controller.h"

#include <M5GFX.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <hal/hal.h>
#include <mooncake_log.h>

namespace screensaver {

namespace {
constexpr std::uint32_t IdleTimeout = 30 * 1000;
// The light goes down slowly until then.
constexpr std::uint32_t FadeEnd = 5 * 60 * 1000;
// On battery it is shorter, with 30 pictures per second at most.
constexpr std::uint32_t BatteryFadeEnd = 2 * 60 * 1000;
constexpr std::uint32_t BatteryFrameMs = 33;
}  // namespace

Controller::~Controller()
{
    stop();
}

void Controller::stop()
{
    if (_fading) {
        screen_off::endFade();
        _fading = false;
    }
    _screensaver.reset();
    _preview_mode = false;
}

void Controller::reset(std::uint32_t now)
{
    stop();
    _last_activity    = now;
    _awaiting_release = false;
}

bool Controller::preview(std::uint32_t now)
{
    reset(now);
    const auto& registration = find(GetHAL().deviceSettings().screensaver);
    if (registration.create == nullptr) {
        mclog::tagWarn("Screensaver", "preview skipped: screensaver is off");
        return false;
    }
    _screensaver = registration.create();
    auto& canvas = GetHAL().gfxCanvas();
    _screensaver->init(canvas.width(), canvas.height(), now);
    _preview_mode = true;
    mclog::tagInfo("Screensaver", "preview {}", registration.id);
    _screensaver->draw(canvas);
    GetHAL().presentGfx();
    return true;
}

bool Controller::update(std::uint32_t now, bool inputActive)
{
    if (inputActive) {
        _last_activity = now;
        if (active()) {
            stop();
            _awaiting_release = true;
            mclog::tagInfo("Screensaver", "wake");
        }
        return _awaiting_release;
    }
    if (_awaiting_release) {
        _last_activity    = now;
        _awaiting_release = false;
        return true;
    }

    const auto idle = now - _last_activity;
    bool redraw     = false;
    if (!active() && idle >= IdleTimeout) {
        const auto& registration = find(GetHAL().deviceSettings().screensaver);
        if (registration.create == nullptr) {
            return false;
        }
        _screensaver = registration.create();
        auto& canvas = GetHAL().gfxCanvas();
        _screensaver->init(canvas.width(), canvas.height(), now);
        redraw = true;
        mclog::tagInfo("Screensaver", "start {}", registration.id);
    }
    if (!active()) {
        return false;
    }
    if (screen_off::isOff()) {
        // Nobody sees it.
        return true;
    }
    if (!_preview_mode) {
        const bool saving = power_save::active();
        if (saving && !redraw && now - _updated_at < BatteryFrameMs) {
            return true;
        }
        _updated_at             = now;
        _fading                 = true;
        const std::uint32_t end = saving ? BatteryFadeEnd : FadeEnd;
        screen_off::fade(static_cast<float>(idle - IdleTimeout) / static_cast<float>(end - IdleTimeout));
    }
    if (_screensaver->update(now) || redraw) {
        _screensaver->draw(GetHAL().gfxCanvas());
        GetHAL().presentGfx();
    }
    return true;
}

}  // namespace screensaver
