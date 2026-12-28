/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_alarms/stop_task.h>
#include <cstdint>
#include <string>
#include <vector>

namespace alarms {

// Writes down what would ring, and gives the answer chosen by the test at once.
class RingView {
public:
    enum class Answer : std::uint8_t {
        None,
        Stop,
        Later,
        Ignored,
    };

    struct Style {
        bool loud         = false;
        bool gentle       = false;
        StopWith stopWith = StopWith::Button;
        int note          = NoNote;
        bool text         = false;
    };

    RingView(const std::string& title, const std::string& subtitle, const Style&, std::uint32_t now)
    {
        rings.push_back({title, now / 1000, subtitle});
    }
    Answer update(std::uint32_t)
    {
        return answer;
    }

    struct Ring {
        std::string title;
        std::uint32_t seconds;
        std::string subtitle;
    };
    static inline std::vector<Ring> rings;
    static inline Answer answer = Answer::Stop;
};

}  // namespace alarms
