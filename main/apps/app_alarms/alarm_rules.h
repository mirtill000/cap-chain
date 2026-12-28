/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Times are minutes of local time from 1 January 1970. Nothing here needs the device.
namespace alarms {

inline constexpr std::size_t MaximumAlarms = 5;
// Those of Quick Notes, one for each note.
inline constexpr int MaximumNotes = 3;
inline constexpr int NoNote       = -1;
// Those with a text, set by the assistant. They are apart from the alarms.
inline constexpr std::size_t MaximumReminders    = 5;
inline constexpr std::size_t MaximumReminderSize = 40;
inline constexpr int MaximumTimerMinutes         = 99;

enum class Repeat : std::uint8_t {
    Once,
    EveryDay,
    Weekdays,
    Weekend,
    Count,
};

struct Alarm {
    int hour      = 7;
    int minute    = 0;
    Repeat repeat = Repeat::Once;
    bool on       = true;
    // The voice note to play, from 0.
    int note = NoNote;
    // What to remember, on one line.
    std::string text = {};

    // It goes away once it has rung.
    bool isReminder() const
    {
        return note != NoNote || !text.empty();
    }

    bool operator==(const Alarm& other) const
    {
        return hour == other.hour && minute == other.minute && repeat == other.repeat && on == other.on &&
               note == other.note && text == other.text;
    }
};

enum class WakeUp : std::uint8_t {
    AtOnce,
    // Light and sound grow slowly.
    Gentle,
    Count,
};

enum class StopWith : std::uint8_t {
    Button,
    Shake,
    Level,
    Count,
};

struct Saved {
    std::vector<Alarm> alarms;
    int timerMinutes = 10;
    // The same for all the alarms.
    WakeUp wakeUp     = WakeUp::AtOnce;
    StopWith stopWith = StopWith::Button;
};

// Without counting the reminders.
bool canAddAlarm(const Saved& saved);
// With a text.
bool canAddReminder(const Saved& saved);
const Alarm* reminderOf(const Saved& saved, int note);
// Takes the place of the one of the same note. Nothing removes it.
void setReminder(Saved& saved, int note, const std::optional<Alarm>& reminder);
// A reminder that rang once is over, an alarm is off.
void endOnce(Saved& saved, std::size_t& index);

const char* repeatName(Repeat repeat);
const char* wakeUpName(WakeUp wakeUp);
const char* stopWithName(StopWith stopWith);

std::string serialize(const Saved& saved);
// Damaged lines are left out.
Saved parse(std::string_view text);

// Whether the alarm rings after the first time and not later than the second. A clock that was set never rings.
// Longer steps come from such a clock.
inline constexpr std::int64_t LongestStep = 10;
bool ringsBetween(const Alarm& alarm, std::int64_t after, std::int64_t until, std::int64_t longest = LongestStep);
// Minutes left, from 1. Nothing when the alarm is off.
std::optional<int> minutesToRing(const Alarm& alarm, std::int64_t now);
// The first time at which any alarm rings after now.
std::optional<std::int64_t> nextRing(const Saved& saved, std::int64_t now);
// The last time at which the alarm had to ring, both ends included: the device was off. Once is only the first time.
std::optional<std::int64_t> lastRing(const Alarm& alarm, std::int64_t from, std::int64_t until);

// Counts down with the milliseconds of the device.
class Countdown {
public:
    enum class State : std::uint8_t {
        Stopped,
        Running,
        Paused,
    };

    void start(std::uint32_t milliseconds, std::uint32_t now);
    void pause(std::uint32_t now);
    void resume(std::uint32_t now);
    void stop();
    // Within a minute and the maximum.
    void addMinutes(int minutes, std::uint32_t now);
    // True once, at the end.
    bool finish(std::uint32_t now);

    State state() const
    {
        return _state;
    }
    std::uint32_t remaining(std::uint32_t now) const;
    // Longest time shown since the start.
    std::uint32_t total() const
    {
        return _total;
    }

private:
    State _state             = State::Stopped;
    std::uint32_t _total     = 0;
    std::uint32_t _left      = 0;
    std::uint32_t _left_from = 0;
};

}  // namespace alarms
