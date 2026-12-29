/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/connection/connection.h>
#include <cstdint>
#include <string>

namespace settings {

// Asks the network for the time once, when the user wants it. Wi-Fi is on only meanwhile.
class ClockSync {
public:
    ~ClockSync()
    {
        stop();
    }

    void start(std::uint32_t now);
    void stop();
    // True when the text changed.
    bool update(std::uint32_t now);

    bool running() const
    {
        return _state == State::Connecting || _state == State::Asking;
    }
    // What it is doing, or when the network gave the time.
    std::string text() const;

private:
    enum class State : std::uint8_t {
        Idle,
        Connecting,
        Asking,
        // The outcome is shown for a moment.
        Finished,
    };

    void show(State state, std::string text, std::uint32_t now);
    void finish(std::string text, std::uint32_t now);

    common::Connection _connection;
    State _state         = State::Idle;
    std::uint32_t _since = 0;
    std::string _text;
    bool _changed = false;
};

}  // namespace settings
