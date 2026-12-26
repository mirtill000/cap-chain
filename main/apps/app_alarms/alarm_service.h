/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "alarm_rules.h"
#include "ring_view.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace alarms {

// Keeps the alarms and the timer going while other apps are used.
class Service {
public:
    // Called by the main loop. True while it rings: the app waits and does not draw.
    bool update(std::uint32_t now);

    // Call it at each frame that must not be interrupted, such as those of a recording. It rings right after.
    void hold()
    {
        _held = true;
    }
    // Something would ring now.
    bool waiting() const
    {
        return _due.has_value();
    }
    // An alarm will ring again in a few minutes.
    bool snoozing() const
    {
        return _snooze.has_value();
    }

    const Saved& saved();
    bool save(const Saved& saved);
    Countdown& timer()
    {
        return _timer;
    }

private:
    struct Due {
        // Empty for the timer.
        std::optional<Alarm> alarm;
        // Times in a row without an answer.
        int ignored = 0;
    };
    struct Snooze {
        Due due;
        std::uint32_t from = 0;
    };

    void checkClock();
    void ring(std::uint32_t now);
    void answer(RingView::Answer answer, std::uint32_t now);

    std::optional<Saved> _saved;
    Countdown _timer;
    std::optional<std::int64_t> _last_minute;
    std::uint32_t _checked_at = 0;
    std::optional<Due> _due;
    std::optional<Due> _ringing;
    std::optional<Snooze> _snooze;
    std::unique_ptr<RingView> _view;
    bool _held = false;
};

Service& service();

// With the clock of 12 or 24 hours chosen in Settings.
std::string timeText(int hour, int minute);

}  // namespace alarms
