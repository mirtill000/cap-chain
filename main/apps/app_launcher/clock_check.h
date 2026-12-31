/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/connection/connection.h>
#include <cstdint>

namespace launcher {

// Turns Wi-Fi on for a few seconds after the start, and then once a day, so that the network corrects the clock. Only
// with Automatic Sync, a time zone and a saved network.
class ClockCheck {
public:
    // While the menus are open. Another user of Wi-Fi takes it over.
    void update(std::uint32_t now, bool wifiTaken);
    // An app opens: it may need the radio. It is tried again later.
    void stop();

private:
    void finish(std::uint32_t now, bool done);

    common::Connection _connection;
    bool _running             = false;
    std::uint32_t _since      = 0;
    std::uint32_t _wait       = 0;
    bool _started             = false;
    std::uint32_t _started_at = 0;
};

}  // namespace launcher
