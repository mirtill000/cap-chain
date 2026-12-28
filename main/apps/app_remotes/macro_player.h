/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "remote_book.h"

#include <apps/common/worker/worker.h>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace remotes {

// Sends saved signals one after the other. Raw IR has to be on.
class MacroPlayer {
public:
    enum class Event : std::uint8_t {
        None,
        // A signal is about to leave.
        Step,
        Finished,
        // A file could not be read, or the signal could not be sent.
        Failed,
    };

    // Files are read by this worker, which has to be polled by its owner.
    explicit MacroPlayer(common::Worker& worker) : _worker(worker)
    {
    }

    // Held means that the button of the last signal is still down.
    void start(std::vector<Step> steps, std::uint32_t now, bool held = false);
    void stop();
    Event update(std::uint32_t now);

    bool playing() const
    {
        return _playing;
    }
    std::size_t index() const
    {
        return _index;
    }
    const std::vector<Step>& steps() const
    {
        return _steps;
    }

private:
    common::Worker& _worker;
    std::vector<Step> _steps;
    std::size_t _index   = 0;
    bool _playing        = false;
    bool _loading        = false;
    bool _failed         = false;
    bool _held           = false;
    std::uint32_t _next  = 0;
    unsigned _generation = 0;
};

}  // namespace remotes
