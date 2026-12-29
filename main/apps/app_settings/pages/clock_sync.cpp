/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "clock_sync.h"

#include "checkup.h"

#include <apps/app_alarms/alarm_service.h>
#include <hal/hal.h>
#include <utility>

namespace settings {

namespace {

constexpr std::uint32_t AnswerMs = 15000;
constexpr std::uint32_t ShownMs  = 4000;

}  // namespace

void ClockSync::start(std::uint32_t now)
{
    if (running()) {
        return;
    }
    if (!hasTimeZone()) {
        finish("Choose the time zone", now);
        return;
    }
    GetHAL().requestTimeSync(true);
    _connection.start();
    show(State::Connecting, "Connecting...", now);
}

void ClockSync::stop()
{
    if (running()) {
        GetHAL().requestTimeSync(false);
    }
    _connection.stop();
    _state = State::Idle;
    _text.clear();
}

std::string ClockSync::text() const
{
    if (!_text.empty()) {
        return _text;
    }
    const auto age = GetHAL().timeSyncAge();
    if (!age) {
        return hasTimeZone() ? "With Wi-Fi" : "Choose the time zone";
    }
    const std::uint32_t minutes = *age / 60000;
    return minutes < 1
               ? "Just done"
               : "Done " + (minutes < 60 ? std::to_string(minutes) + " min" : std::to_string(minutes / 60) + " h") +
                     " ago";
}

void ClockSync::show(State state, std::string text, std::uint32_t now)
{
    _state   = state;
    _text    = std::move(text);
    _since   = now;
    _changed = true;
}

void ClockSync::finish(std::string text, std::uint32_t now)
{
    stop();
    show(State::Finished, std::move(text), now);
}

bool ClockSync::update(std::uint32_t now)
{
    if (running()) {
        const auto connection = _connection.update();
        if (!GetHAL().isTimeSyncRequested()) {
            DateTime time;
            finish(GetHAL().getDateTime(time) ? "Done, " + alarms::timeText(time.hour, time.minute) : "Done", now);
        } else if (connection == common::Connection::State::NotSetUp ||
                   connection == common::Connection::State::Failed) {
            finish(_connection.message(), now);
        } else if (_state == State::Connecting && connection == common::Connection::State::Connected) {
            show(State::Asking, "Asking the time...", now);
        } else if (_state == State::Asking && now - _since >= AnswerMs) {
            finish("No answer", now);
        }
    } else if (_state == State::Finished && now - _since >= ShownMs) {
        show(State::Idle, {}, now);
    }
    return std::exchange(_changed, false);
}

}  // namespace settings
