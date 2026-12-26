/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace common {

// Uses the saved Wi-Fi networks for as long as an app needs them.
class Connection {
public:
    enum class State : std::uint8_t {
        Off,
        Connecting,
        Connected,
        // No network was saved in Settings.
        NotSetUp,
        Failed,
    };

    ~Connection()
    {
        stop();
    }

    void start();
    void stop();
    State update();
    State state() const
    {
        return _state;
    }
    // Short text for a state without a connection.
    const char* message() const;

private:
    State _state              = State::Off;
    std::uint32_t _started_at = 0;
};

}  // namespace common
