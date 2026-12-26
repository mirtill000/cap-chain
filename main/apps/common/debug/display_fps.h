/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

// Define this at compile time (or change it temporarily while profiling).
// When disabled, the monitor has no state and its inline methods are no-ops.
#ifndef CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
#define CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG 0
#endif

#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
#include <mooncake_log.h>
#endif

#include <cstdint>

namespace display_debug {

class DisplayFpsMonitor final {
public:
    void recordFrame()
    {
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
        ++_frames;
#endif
    }

    void update(std::uint32_t now)
    {
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
        const std::uint32_t elapsed = now - _window_start;
        if (elapsed < 1000) {
            return;
        }
        mclog::tagInfo("FPS", "display fps: {}", (_frames * 1000U + elapsed / 2U) / elapsed);
        _frames       = 0;
        _window_start = now;
#else
        (void)now;
#endif
    }

private:
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
    std::uint32_t _frames       = 0;
    std::uint32_t _window_start = 0;
#endif
};

}  // namespace display_debug
