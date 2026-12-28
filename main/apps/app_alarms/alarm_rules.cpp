/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "alarm_rules.h"

#include <algorithm>
#include <cstdio>

namespace {

constexpr std::int64_t MinutesPerDay = 24 * 60;
constexpr std::uint32_t MinuteMs     = 60 * 1000;

bool ringsOnDay(alarms::Repeat repeat, std::int64_t day)
{
    // The first day was a Thursday. Sunday is 0.
    const auto weekday = (day + 4) % 7;
    const bool weekend = weekday == 0 || weekday == 6;
    switch (repeat) {
        case alarms::Repeat::Weekdays:
            return !weekend;
        case alarms::Repeat::Weekend:
            return weekend;
        default:
            return true;
    }
}

}  // namespace

namespace alarms {

bool canAddAlarm(const Saved& saved)
{
    return std::count_if(saved.alarms.begin(), saved.alarms.end(), [](const Alarm& alarm) {
               return !alarm.isReminder();
           }) < static_cast<std::ptrdiff_t>(MaximumAlarms);
}

bool canAddReminder(const Saved& saved)
{
    return std::count_if(saved.alarms.begin(), saved.alarms.end(), [](const Alarm& alarm) {
               return !alarm.text.empty();
           }) < static_cast<std::ptrdiff_t>(MaximumReminders);
}

const Alarm* reminderOf(const Saved& saved, int note)
{
    const auto found = std::find_if(saved.alarms.begin(), saved.alarms.end(),
                                    [note](const Alarm& alarm) { return note != NoNote && alarm.note == note; });
    return found == saved.alarms.end() ? nullptr : &*found;
}

void setReminder(Saved& saved, int note, const std::optional<Alarm>& reminder)
{
    saved.alarms.erase(std::remove_if(saved.alarms.begin(), saved.alarms.end(),
                                      [note](const Alarm& alarm) { return alarm.note == note; }),
                       saved.alarms.end());
    if (reminder) {
        saved.alarms.push_back(*reminder);
        saved.alarms.back().note = note;
    }
}

void endOnce(Saved& saved, std::size_t& index)
{
    if (!saved.alarms[index].isReminder()) {
        saved.alarms[index++].on = false;
    } else {
        saved.alarms.erase(saved.alarms.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

const char* repeatName(Repeat repeat)
{
    switch (repeat) {
        case Repeat::EveryDay:
            return "Every day";
        case Repeat::Weekdays:
            return "Weekdays";
        case Repeat::Weekend:
            return "Weekend";
        default:
            return "Once";
    }
}

const char* wakeUpName(WakeUp wakeUp)
{
    return wakeUp == WakeUp::Gentle ? "Gentle" : "At once";
}

const char* stopWithName(StopWith stopWith)
{
    switch (stopWith) {
        case StopWith::Shake:
            return "Shake it";
        case StopWith::Level:
            return "Keep it level";
        default:
            return "OK";
    }
}

TimerMinutes usualTimerMinutes()
{
    TimerMinutes minutes{};
    for (std::size_t kind = 0; kind < TimerKinds.size(); ++kind) {
        minutes[kind] = TimerKinds[kind].minutes;
    }
    return minutes;
}

// "T 10" for the timer without a name, "M 1 11" for the minutes of another kind when they are not the usual ones, "K 1"
// for the last kind. "W 1 2" for waking up and stopping, then "A 07:30 2 1" for each alarm: time, repeat and whether
// it is on. "N 18:00 0 2" is a reminder: the last number is the note.
// "R 18:00 0 call home" is one with a text.
std::string serialize(const Saved& saved)
{
    char line[32] = {};
    std::snprintf(line, sizeof(line), "T %d\n", saved.timerMinutes[0]);
    std::string text = line;
    for (std::size_t kind = 1; kind < TimerKinds.size(); ++kind) {
        if (saved.timerMinutes[kind] != TimerKinds[kind].minutes) {
            std::snprintf(line, sizeof(line), "M %d %d\n", static_cast<int>(kind), saved.timerMinutes[kind]);
            text += line;
        }
    }
    if (saved.timerKind != 0) {
        std::snprintf(line, sizeof(line), "K %d\n", static_cast<int>(saved.timerKind));
        text += line;
    }
    if (saved.wakeUp != WakeUp::AtOnce || saved.stopWith != StopWith::Button) {
        std::snprintf(line, sizeof(line), "W %d %d\n", static_cast<int>(saved.wakeUp),
                      static_cast<int>(saved.stopWith));
        text += line;
    }
    for (const auto& alarm : saved.alarms) {
        if (alarm.note != NoNote) {
            std::snprintf(line, sizeof(line), "N %02d:%02d %d %d\n", alarm.hour, alarm.minute,
                          static_cast<int>(alarm.repeat), alarm.note);
            text += line;
            continue;
        }
        if (!alarm.text.empty()) {
            std::snprintf(line, sizeof(line), "R %02d:%02d %d ", alarm.hour, alarm.minute,
                          static_cast<int>(alarm.repeat));
            text += line + alarm.text + "\n";
            continue;
        }
        std::snprintf(line, sizeof(line), "A %02d:%02d %d %d\n", alarm.hour, alarm.minute,
                      static_cast<int>(alarm.repeat), alarm.on ? 1 : 0);
        text += line;
    }
    return text;
}

Saved parse(std::string_view text)
{
    Saved saved;
    while (!text.empty()) {
        const std::string line(text.substr(0, text.find('\n')));
        text.remove_prefix(std::min(text.size(), line.size() + 1));
        int hour    = 0;
        int minute  = 0;
        int repeat  = 0;
        int on      = 0;
        int minutes = 0;
        int wake    = 0;
        int stop    = 0;
        // Of a timer.
        int kind_index = 0;
        if (std::sscanf(line.c_str(), "T %3d", &minutes) == 1) {
            if (minutes >= 1 && minutes <= MaximumTimerMinutes) {
                saved.timerMinutes[0] = minutes;
            }
        } else if (std::sscanf(line.c_str(), "M %3d %3d", &kind_index, &minutes) == 2) {
            if (kind_index >= 1 && kind_index < static_cast<int>(TimerKinds.size()) && minutes >= 1 &&
                minutes <= MaximumTimerMinutes) {
                saved.timerMinutes[static_cast<std::size_t>(kind_index)] = minutes;
            }
        } else if (std::sscanf(line.c_str(), "K %3d", &kind_index) == 1) {
            if (kind_index >= 0 && kind_index < static_cast<int>(TimerKinds.size())) {
                saved.timerKind = static_cast<std::size_t>(kind_index);
            }
        } else if (std::sscanf(line.c_str(), "W %3d %3d", &wake, &stop) == 2) {
            if (wake >= 0 && wake < static_cast<int>(WakeUp::Count) && stop >= 0 &&
                stop < static_cast<int>(StopWith::Count)) {
                saved.wakeUp   = static_cast<WakeUp>(wake);
                saved.stopWith = static_cast<StopWith>(stop);
            }
        } else {
            // The last number of a note is the note.
            char kind = 0;
            int start = 0;
            const int count =
                std::sscanf(line.c_str(), "%c %3d:%3d %3d %n%3d", &kind, &hour, &minute, &repeat, &start, &on);
            if (count < (kind == 'R' ? 4 : 5) || hour < 0 || hour >= 24 || minute < 0 || minute >= 60 || repeat < 0 ||
                repeat >= static_cast<int>(Repeat::Count)) {
                continue;
            }
            const Alarm alarm{hour, minute, static_cast<Repeat>(repeat), kind == 'N' || on != 0,
                              kind == 'N' ? on : NoNote};
            if (kind == 'A' && canAddAlarm(saved)) {
                saved.alarms.push_back(alarm);
            } else if (kind == 'R' && start > 0 && canAddReminder(saved)) {
                saved.alarms.push_back({hour, minute, static_cast<Repeat>(repeat), true, NoNote,
                                        line.substr(static_cast<std::size_t>(start))});
                if (saved.alarms.back().text.empty()) {
                    saved.alarms.pop_back();
                }
            } else if (kind == 'N' && on >= 0 && on < MaximumNotes) {
                setReminder(saved, on, alarm);
            }
        }
    }
    return saved;
}

std::optional<int> minutesToRing(const Alarm& alarm, std::int64_t now)
{
    if (!alarm.on || now < 0) {
        return std::nullopt;
    }
    const std::int64_t today = now / MinutesPerDay;
    // Today it may be too late, so a week has eight days.
    for (std::int64_t day = today; day <= today + 7; ++day) {
        const std::int64_t time = day * MinutesPerDay + alarm.hour * 60 + alarm.minute;
        if (time > now && ringsOnDay(alarm.repeat, day)) {
            return static_cast<int>(time - now);
        }
    }
    return std::nullopt;
}

std::optional<std::int64_t> nextRing(const Saved& saved, std::int64_t now)
{
    std::optional<std::int64_t> next;
    for (const auto& alarm : saved.alarms) {
        if (const auto left = minutesToRing(alarm, now); left && (!next || now + *left < *next)) {
            next = now + *left;
        }
    }
    return next;
}

std::optional<std::int64_t> lastRing(const Alarm& alarm, std::int64_t from, std::int64_t until)
{
    if (from <= 0) {
        return std::nullopt;
    }
    const auto left = minutesToRing(alarm, from - 1);
    if (!left || from - 1 + *left > until) {
        return std::nullopt;
    }
    std::int64_t last = from - 1 + *left;
    if (alarm.repeat == Repeat::Once) {
        return last;
    }
    // Every alarm rings at least once in eight days.
    for (std::int64_t day = until / MinutesPerDay; day >= until / MinutesPerDay - 7; --day) {
        const std::int64_t time = day * MinutesPerDay + alarm.hour * 60 + alarm.minute;
        if (time <= until && ringsOnDay(alarm.repeat, day)) {
            return std::max(last, time);
        }
    }
    return last;
}

bool ringsBetween(const Alarm& alarm, std::int64_t after, std::int64_t until, std::int64_t longest)
{
    if (until <= after || until - after > longest) {
        return false;
    }
    const auto left = minutesToRing(alarm, after);
    return left && after + *left <= until;
}

void Countdown::start(std::uint32_t milliseconds, std::uint32_t now)
{
    _state     = State::Running;
    _total     = milliseconds;
    _left      = milliseconds;
    _left_from = now;
}

std::uint32_t Countdown::remaining(std::uint32_t now) const
{
    if (_state != State::Running) {
        return _left;
    }
    const std::uint32_t elapsed = now - _left_from;
    return elapsed >= _left ? 0 : _left - elapsed;
}

void Countdown::pause(std::uint32_t now)
{
    if (_state == State::Running) {
        _left  = remaining(now);
        _state = State::Paused;
    }
}

void Countdown::resume(std::uint32_t now)
{
    if (_state == State::Paused) {
        _left_from = now;
        _state     = State::Running;
    }
}

void Countdown::stop()
{
    _state = State::Stopped;
    _left  = 0;
    _total = 0;
}

void Countdown::addMinutes(int minutes, std::uint32_t now)
{
    if (_state == State::Stopped) {
        return;
    }
    constexpr std::uint32_t Longest = static_cast<std::uint32_t>(MaximumTimerMinutes) * MinuteMs;
    const std::uint32_t change      = static_cast<std::uint32_t>(minutes < 0 ? -minutes : minutes) * MinuteMs;
    const std::uint32_t left        = remaining(now);
    if (minutes < 0 && left <= change) {
        return;
    }
    _left      = std::min(minutes < 0 ? left - change : left + change, std::max(left, Longest));
    _left_from = now;
    _total     = std::max(_total, _left);
}

std::optional<int> Timers::start(std::string name, std::uint32_t milliseconds, std::uint32_t now)
{
    if (full()) {
        return std::nullopt;
    }
    again(std::move(name), milliseconds, now);
    return _last_id;
}

void Timers::again(std::string name, std::uint32_t milliseconds, std::uint32_t now)
{
    Timer timer{++_last_id, std::move(name), {}};
    timer.countdown.start(milliseconds, now);
    _timers.push_back(std::move(timer));
}

Countdown* Timers::find(int id)
{
    const auto found =
        std::find_if(_timers.begin(), _timers.end(), [id](const Timer& timer) { return timer.id == id; });
    return found == _timers.end() ? nullptr : &found->countdown;
}

void Timers::remove(int id)
{
    _timers.erase(std::remove_if(_timers.begin(), _timers.end(), [id](const Timer& timer) { return timer.id == id; }),
                  _timers.end());
}

std::optional<std::string> Timers::finish(std::uint32_t now)
{
    auto first = _timers.end();
    for (auto timer = _timers.begin(); timer != _timers.end(); ++timer) {
        if (timer->countdown.finished(now) &&
            (first == _timers.end() || timer->countdown.late(now) > first->countdown.late(now))) {
            first = timer;
        }
    }
    if (first == _timers.end()) {
        return std::nullopt;
    }
    std::string name = std::move(first->name);
    _timers.erase(first);
    return name;
}

}  // namespace alarms
