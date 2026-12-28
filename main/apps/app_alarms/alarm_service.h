/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "alarm_rules.h"

#include <apps/app_alarms/ring_view.h>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace alarms {

// Keeps the alarms and the timers going while other apps are used.
class Service {
public:
    // Called by the main loop. True while it rings: the app waits and does not draw.
    bool update(std::uint32_t now);

    // Call it at each frame that must not be interrupted, such as those of a recording. It rings right after.
    void hold()
    {
        _held = true;
    }
    // Nothing rings before the first screen is ready, with its light.
    void start()
    {
        _started = true;
    }
    // Something would ring now.
    bool waiting() const
    {
        return _due.has_value();
    }
    // Something will ring, or is ringing: turning the device off could lose it.
    bool awaited() const
    {
        return !_started || _next || _due || _view != nullptr || !_notes.empty() || !_snoozes.empty() ||
               !_timers.empty();
    }
    // Rings now, to hear how an alarm wakes up.
    void tryAlarm();
    // An alarm will ring again in a few minutes.
    bool snoozing() const
    {
        return !_snoozes.empty();
    }

    // Time of an alarm that nobody answered, or that found the device off, in minutes of local time. Kept until
    // cleared.
    std::optional<std::int64_t> missed();
    void clearMissed();

    const Saved& saved();
    bool save(const Saved& saved);
    Timers& timers()
    {
        return _timers;
    }

private:
    struct Due {
        // Empty for the timer.
        std::optional<Alarm> alarm;
        // Times in a row without an answer.
        int ignored = 0;
        // When it had to ring, in minutes of local time.
        std::int64_t at = 0;
        // After some more minutes. Then it is not gentle.
        bool again = false;
        bool trial = false;
        // Of the timer.
        std::string name = {};
    };
    struct Snooze {
        Due due;
        std::uint32_t from = 0;
    };

    void checkClock();
    // What happened to the alarms while the device was off.
    void checkPast(std::int64_t minute);
    // Remembers the next ring, and asks the power chip to turn on the device for it.
    void plan(std::int64_t seconds);
    void miss(std::int64_t at);
    // Those of the alarms that were changed, turned off or deleted do not ring again.
    void forgetSnoozes(const std::vector<Alarm>& before, const std::vector<Alarm>& after);
    // As soon as possible.
    void ring(const Due& due);
    void ring(std::uint32_t now);
    void answer(RingView::Answer answer, std::uint32_t now);

    std::optional<Saved> _saved;
    Timers _timers;
    std::optional<std::int64_t> _last_minute;
    std::optional<std::int64_t> _next;
    std::optional<std::int64_t> _missed;
    bool _missed_loaded = false;
    // The alarms changed since the last plan.
    bool _planned = false;
    // The last minute looked at, that of the last plan, and the clock then.
    std::int64_t _planned_at     = 0;
    std::uint32_t _clock_changes = 0;
    bool _started                = false;
    std::uint32_t _checked_at    = 0;
    std::optional<Due> _due;
    std::optional<Due> _ringing;
    // Reminders, and what an alarm has overtaken.
    std::deque<Due> _notes;
    std::vector<Snooze> _snoozes;
    std::unique_ptr<RingView> _view;
    bool _held = false;
};

Service& service();

// With the clock of 12 or 24 hours chosen in Settings.
std::string timeText(int hour, int minute);

}  // namespace alarms
