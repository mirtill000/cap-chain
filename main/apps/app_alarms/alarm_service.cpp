/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "alarm_service.h"

#include <algorithm>
#include <apps/app_pet/pet_clock.h>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

namespace {

constexpr char Tag[]              = "Alarms";
constexpr char SavedKey[]         = "alarms";
constexpr std::uint32_t CheckMs   = 1000;
constexpr int SnoozeMinutes       = 5;
constexpr std::uint32_t SnoozeMs  = SnoozeMinutes * 60 * 1000;
constexpr int MaximumIgnored      = 3;
constexpr std::int64_t NoSeconds  = -1;
constexpr std::int64_t MinuteSize = 60;

}  // namespace

namespace alarms {

Service& service()
{
    static Service instance;
    return instance;
}

std::string timeText(int hour, int minute)
{
    char text[16] = {};
    if (GetHAL().deviceSettings().use24HourClock) {
        std::snprintf(text, sizeof(text), "%02d:%02d", hour, minute);
    } else {
        std::snprintf(text, sizeof(text), "%d:%02d %s", hour % 12 == 0 ? 12 : hour % 12, minute,
                      hour < 12 ? "AM" : "PM");
    }
    return text;
}

const Saved& Service::saved()
{
    if (!_saved) {
        _saved = parse(GetHAL().loadAppText(SavedKey));
    }
    return *_saved;
}

bool Service::save(const Saved& saved)
{
    _saved = saved;
    if (!GetHAL().saveAppText(SavedKey, serialize(saved))) {
        mclog::tagWarn(Tag, "failed to save");
        return false;
    }
    return true;
}

void Service::checkClock()
{
    const std::int64_t seconds = pet::secondsNow(NoSeconds);
    if (seconds == NoSeconds) {
        return;
    }
    const std::int64_t minute = seconds / MinuteSize;
    const std::int64_t last   = _last_minute.value_or(minute);
    _last_minute              = minute;
    if (minute == last) {
        return;
    }
    Saved updated = saved();
    bool changed  = false;
    for (auto& alarm : updated.alarms) {
        if (ringsBetween(alarm, last, minute)) {
            // Two at the same time ring once.
            _due = Due{alarm};
            if (alarm.repeat == Repeat::Once) {
                alarm.on = false;
                changed  = true;
            }
        }
    }
    if (changed) {
        save(updated);
    }
}

bool Service::update(std::uint32_t now)
{
    const bool held = std::exchange(_held, false);
    if (now - _checked_at >= CheckMs) {
        _checked_at = now;
        checkClock();
    }
    if (!_due) {
        // An alarm has the precedence: the other one waits for the answer.
        if (_snooze && now - _snooze->from >= SnoozeMs) {
            _due = _snooze->due;
            _snooze.reset();
        } else if (_timer.finish(now)) {
            _due = Due{};
        }
    }
    if (_view == nullptr) {
        if (!_due || held) {
            return false;
        }
        ring(now);
    }
    if (const auto result = _view->update(now); result != RingView::Answer::None) {
        answer(result, now);
    }
    return true;
}

void Service::ring(std::uint32_t now)
{
    _ringing = std::exchange(_due, std::nullopt);
    mclog::tagInfo(Tag, "ringing: {}", _ringing->alarm ? "alarm" : "timer");
    const auto& alarm = _ringing->alarm;
    _view             = std::make_unique<RingView>(alarm ? timeText(alarm->hour, alarm->minute) : "Time is up",
                                       alarm ? "Alarm" : "Timer", now);
}

void Service::answer(RingView::Answer answer, std::uint32_t now)
{
    _view.reset();
    Due due = *std::exchange(_ringing, std::nullopt);
    if (answer == RingView::Answer::Ignored) {
        ++due.ignored;
        mclog::tagInfo(Tag, "no answer");
    }
    const bool again = answer == RingView::Answer::Later ||
                       (answer == RingView::Answer::Ignored && due.alarm && due.ignored < MaximumIgnored);
    if (!again) {
        return;
    }
    if (due.alarm) {
        _snooze = Snooze{due, now};
    } else {
        _timer.start(SnoozeMs, now);
    }
}

}  // namespace alarms
