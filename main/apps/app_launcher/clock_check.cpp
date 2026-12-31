/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "clock_check.h"

#include <apps/app_settings/pages/checkup.h>
#include <apps/common/screen_off/screen_off.h>
#include <hal/hal.h>

namespace {

// The first screen must be there, and quick to answer.
constexpr std::uint32_t FirstWaitMs = 4000;
constexpr std::uint32_t LongestMs   = 45000;
constexpr std::uint32_t AgainMs     = 24U * 60 * 60 * 1000;
constexpr std::uint32_t RetryMs     = 6U * 60 * 60 * 1000;

bool isWanted()
{
    return GetHAL().deviceSettings().autoTimeSync && settings::hasTimeZone() && !GetHAL().savedWifiNames().empty();
}

}  // namespace

namespace launcher {

void ClockCheck::finish(std::uint32_t now, bool done)
{
    _running = false;
    _since   = now;
    _wait    = done ? AgainMs : RetryMs;
}

void ClockCheck::stop()
{
    if (_running) {
        _connection.stop();
        _running = false;
        _since   = GetHAL().millis();
        _wait    = FirstWaitMs;
    }
}

void ClockCheck::update(std::uint32_t now, bool wifiTaken)
{
    if (!_started) {
        _started = true;
        _since   = now;
        _wait    = FirstWaitMs;
    }
    const auto age = GetHAL().timeSyncAge();
    if (!_running) {
        if (now - _since < _wait) {
            return;
        }
        if (age && *age < AgainMs) {
            // Already done with the Wi-Fi of something else.
            _since = now;
            _wait  = AgainMs - *age;
        } else if (wifiTaken || screen_off::isOff() || !isWanted()) {
            // Soon again: the settings may change, the other one may ask for the time, and in the dark the device
            // rests.
            _since = now;
            _wait  = FirstWaitMs;
        } else {
            _running    = true;
            _started_at = now;
            _connection.start();
        }
        return;
    }
    if (wifiTaken) {
        _connection.leave();
        finish(now, false);
        _wait = FirstWaitMs;
        return;
    }
    const auto state = _connection.update();
    const bool done  = age && *age <= now - _started_at;
    if (done || state == common::Connection::State::Failed || state == common::Connection::State::NotSetUp ||
        now - _started_at >= LongestMs) {
        _connection.stop();
        finish(now, done);
    }
}

}  // namespace launcher
