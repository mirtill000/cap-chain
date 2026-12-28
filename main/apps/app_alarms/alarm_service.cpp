/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "alarm_service.h"

#include "real_time.h"

#include <algorithm>
#include <apps/app_pet/pet_clock.h>
#include <charconv>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

namespace {

constexpr char Tag[]              = "Alarms";
constexpr char SavedKey[]         = "alarms";
constexpr char NextKey[]          = "alarm_next";
constexpr char MissedKey[]        = "alarm_missed";
constexpr std::uint32_t CheckMs   = 1000;
constexpr int SnoozeMinutes       = 5;
constexpr std::uint32_t SnoozeMs  = SnoozeMinutes * 60 * 1000;
constexpr int MaximumIgnored      = 3;
constexpr std::int64_t NoSeconds  = -1;
constexpr std::int64_t MinuteSize = 60;
// After more minutes than these an alarm is missed, not late.
constexpr std::int64_t LatestRing = 15;
// Minutes of a step due to daylight saving time, with some margin.
constexpr std::int64_t SeasonStep = 70;
// The power chip acts later than the alarm. When the device is on, it has already been asked for the next one.
constexpr std::int64_t WakeDelay = 20;

std::optional<std::int64_t> loadMinute(const char* key)
{
    const std::string text = GetHAL().loadAppText(key);
    std::int64_t minute    = 0;
    const auto result      = std::from_chars(text.data(), text.data() + text.size(), minute);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size() || minute <= 0) {
        return std::nullopt;
    }
    return minute;
}

void saveMinute(const char* key, const std::optional<std::int64_t>& minute)
{
    if (!GetHAL().saveAppText(key, minute ? std::to_string(*minute) : std::string())) {
        mclog::tagWarn(Tag, "failed to save {}", key);
    }
}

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
    forgetSnoozes(this->saved().alarms, saved.alarms);
    if (const std::int64_t now = pet::secondsNow(NoSeconds); now != NoSeconds && _last_minute) {
        // In the hour that comes twice, what is chosen now must ring.
        _last_minute = std::min(*_last_minute, now / MinuteSize);
    }
    _saved   = saved;
    _planned = false;
    if (!GetHAL().saveAppText(SavedKey, serialize(saved))) {
        mclog::tagWarn(Tag, "failed to save");
        return false;
    }
    return true;
}

void Service::forgetSnoozes(const std::vector<Alarm>& before, const std::vector<Alarm>& after)
{
    // An alarm that rings once is already off when it waits.
    const auto has = [](const std::vector<Alarm>& alarms, Alarm alarm, bool on) {
        alarm.on = on;
        return std::find(alarms.begin(), alarms.end(), alarm) != alarms.end();
    };
    _snoozes.erase(std::remove_if(_snoozes.begin(), _snoozes.end(),
                                  [&](const Snooze& snooze) {
                                      const Alarm& alarm = *snooze.due.alarm;
                                      const bool was_on  = has(before, alarm, true);
                                      const bool is_on   = has(after, alarm, true);
                                      return !is_on &&
                                             (was_on || (has(before, alarm, false) && !has(after, alarm, false)));
                                  }),
                   _snoozes.end());
}

void Service::checkClock()
{
    const std::int64_t seconds = pet::secondsNow(NoSeconds);
    if (seconds == NoSeconds) {
        return;
    }
    const std::int64_t minute = seconds / MinuteSize;
    if (!_last_minute) {
        checkPast(minute);
    }
    const std::int64_t last = _last_minute.value_or(minute);
    const bool was_set      = _clock_changes != GetHAL().clockChanges();
    _clock_changes          = GetHAL().clockChanges();
    if (minute < last && !was_set && last - minute <= SeasonStep) {
        // Daylight saving time has ended, or the network has corrected the clock: all this has already rung.
        if (!_planned || minute != _planned_at) {
            plan(seconds);
        }
        return;
    }
    _last_minute = minute;
    if (minute == last) {
        if (!_planned) {
            plan(seconds);
        }
        return;
    }
    Saved updated = saved();
    bool changed  = false;
    for (std::size_t index = 0; index < updated.alarms.size();) {
        const Alarm alarm = updated.alarms[index];
        if (!ringsBetween(alarm, last, minute, was_set ? LongestStep : SeasonStep)) {
            ++index;
            continue;
        }
        // Two at the same time ring once, but no note is lost.
        ring({alarm, 0, last + *minutesToRing(alarm, last)});
        if (alarm.repeat == Repeat::Once) {
            endOnce(updated, index);
            changed = true;
        } else {
            ++index;
        }
    }
    if (changed) {
        save(updated);
    }
    plan(seconds);
}

void Service::checkPast(std::int64_t minute)
{
    _next = loadMinute(NextKey);
    if (!_next || *_next > minute) {
        return;
    }
    Saved updated = saved();
    bool changed  = false;
    std::optional<std::int64_t> too_late;
    for (std::size_t index = 0; index < updated.alarms.size();) {
        const Alarm alarm = updated.alarms[index];
        const auto time   = lastRing(alarm, *_next, minute);
        if (!time) {
            ++index;
            continue;
        }
        if (minute - *time > LatestRing) {
            too_late = std::max(*time, too_late.value_or(0));
        } else {
            ring({alarm, 0, *time});
        }
        if (alarm.repeat == Repeat::Once) {
            endOnce(updated, index);
            changed = true;
        } else {
            ++index;
        }
    }
    if (too_late) {
        miss(*too_late);
    }
    if (changed) {
        save(updated);
    }
}

void Service::plan(std::int64_t seconds)
{
    _planned        = true;
    _planned_at     = seconds / MinuteSize;
    const auto next = nextRing(saved(), std::max(_planned_at, _last_minute.value_or(0)));
    if (next != _next) {
        _next = next;
        saveMinute(NextKey, _next);
    }
    // Each minute, because its clock is not the one of the alarms.
    const std::int64_t left = _next ? realSecondsBetween(seconds, *_next * MinuteSize) + WakeDelay : 0;
    if (!GetHAL().setWakeTimer(static_cast<std::uint32_t>(left))) {
        mclog::tagWarn(Tag, "the device cannot turn itself on");
    }
}

void Service::ring(const Due& due)
{
    if (due.alarm && due.alarm->isReminder()) {
        _notes.push_back(due);
    } else if (!_due || _due->at <= due.at) {
        // Two alarms ring once. All the rest that waits for the end of a recording rings later.
        if (_due && (!_due->alarm || _due->alarm->isReminder() || _due->again)) {
            _notes.push_front(*_due);
        }
        _due = due;
    }
}

void Service::tryAlarm()
{
    const std::int64_t minute = pet::secondsNow(0) / MinuteSize % (24 * 60);
    Due due;
    due.alarm         = Alarm{};
    due.alarm->hour   = static_cast<int>(minute / 60);
    due.alarm->minute = static_cast<int>(minute % 60);
    due.trial         = true;
    _due              = due;
}

void Service::miss(std::int64_t at)
{
    mclog::tagInfo(Tag, "missed");
    _missed        = at;
    _missed_loaded = true;
    saveMinute(MissedKey, _missed);
}

std::optional<std::int64_t> Service::missed()
{
    if (!_missed_loaded) {
        _missed_loaded = true;
        _missed        = loadMinute(MissedKey);
    }
    return _missed;
}

void Service::clearMissed()
{
    if (missed()) {
        _missed.reset();
        saveMinute(MissedKey, _missed);
    }
}

bool Service::update(std::uint32_t now)
{
    const bool held = std::exchange(_held, false) || !_started;
    if (now - _checked_at >= CheckMs) {
        _checked_at = now;
        checkClock();
    }
    if (!_due && _view == nullptr && !_notes.empty()) {
        _due = _notes.front();
        _notes.pop_front();
    }
    if (!_due) {
        const auto snooze = std::find_if(_snoozes.begin(), _snoozes.end(),
                                         [now](const Snooze& other) { return now - other.from >= SnoozeMs; });
        if (snooze != _snoozes.end()) {
            _due = snooze->due;
            _snoozes.erase(snooze);
        } else if (_view == nullptr) {
            // One at a time: the others wait at 0:00.
            if (auto name = _timers.finish(now); name) {
                _due       = Due{};
                _due->name = std::move(*name);
            }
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
    RingView::Style style;
    const bool reminder = alarm && alarm->isReminder();
    if (reminder) {
        style.loud = true;
        style.note = alarm->note;
        style.text = !alarm->text.empty();
    } else if (alarm) {
        style = {true, saved().wakeUp == WakeUp::Gentle && !_ringing->again, saved().stopWith};
    }
    const std::string subtitle =
        !alarm ? _ringing->name : (!alarm->text.empty() ? alarm->text : (reminder ? "Quick Notes" : "Alarm"));
    _view =
        std::make_unique<RingView>(alarm ? timeText(alarm->hour, alarm->minute) : "Time is up", subtitle, style, now);
}

void Service::answer(RingView::Answer answer, std::uint32_t now)
{
    _view.reset();
    Due due = *std::exchange(_ringing, std::nullopt);
    if (answer == RingView::Answer::Ignored) {
        ++due.ignored;
        mclog::tagInfo(Tag, "no answer");
    }
    if (due.trial) {
        return;
    }
    const bool again = answer == RingView::Answer::Later ||
                       (answer == RingView::Answer::Ignored && due.alarm && due.ignored < MaximumIgnored);
    if (!again) {
        if (due.alarm && answer == RingView::Answer::Ignored) {
            miss(due.at);
        }
        return;
    }
    if (due.alarm && due.alarm->isReminder()) {
        // It has its own time, so that an alarm can wait too.
        Saved updated             = saved();
        const std::int64_t minute = pet::secondsNow(0) / MinuteSize + SnoozeMinutes;
        const bool free =
            due.alarm->text.empty() ? reminderOf(updated, due.alarm->note) == nullptr : canAddReminder(updated);
        if (due.alarm->repeat == Repeat::Once && free) {
            Alarm later  = *due.alarm;
            later.hour   = static_cast<int>(minute % (24 * 60) / 60);
            later.minute = static_cast<int>(minute % 60);
            if (later.text.empty()) {
                setReminder(updated, later.note, later);
            } else {
                updated.alarms.push_back(later);
            }
            save(updated);
            return;
        }
    }
    if (due.alarm) {
        due.again = true;
        _snoozes.push_back({due, now});
    } else {
        _timers.again(due.name, SnoozeMs, now);
    }
}

}  // namespace alarms
