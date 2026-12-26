/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_remotes/macro_player.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <string>

namespace launcher {

// Sends a macro of Remotes from the dashboard. IR is on only meanwhile.
class MacroRunner {
public:
    ~MacroRunner()
    {
        stop();
    }

    void start(const std::string& name);
    void stop();
    // True when the text or the progress changed.
    bool update(std::uint32_t now);

    bool running() const
    {
        return _state == State::Loading || _state == State::Playing;
    }
    bool sent() const
    {
        return _state == State::Sent;
    }
    // From 0 to 1.
    float progress() const;
    // Empty before the first start.
    std::string text() const;

private:
    enum class State : std::uint8_t {
        Idle,
        Loading,
        Playing,
        Sent,
        Missing,
        Failed,
    };

    void finish(State state);

    common::Worker _worker;
    remotes::MacroPlayer _player{_worker};
    State _state       = State::Idle;
    bool _infrared_on  = false;
    bool _changed      = false;
    std::size_t _count = 0;
};

}  // namespace launcher
