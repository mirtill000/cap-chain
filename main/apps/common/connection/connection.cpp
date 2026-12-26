/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "connection.h"

#include <hal/hal.h>

namespace {

constexpr std::uint32_t TimeoutMs = 30000;

}  // namespace

namespace common {

void Connection::start()
{
    if (_state == State::Connecting || _state == State::Connected) {
        return;
    }
    _started_at = GetHAL().millis();
    _state      = GetHAL().startWifiStation() ? State::Connecting : State::NotSetUp;
}

void Connection::stop()
{
    if (_state != State::Off && _state != State::NotSetUp) {
        GetHAL().stopWifiStation();
    }
    _state = State::Off;
}

Connection::State Connection::update()
{
    auto& hal = GetHAL();
    if (_state == State::Connecting) {
        if (hal.isWifiConnected()) {
            _state = State::Connected;
        } else if (hal.getWifiState() == WifiState::Failed || hal.millis() - _started_at >= TimeoutMs) {
            hal.stopWifiStation();
            _state = State::Failed;
        }
    } else if (_state == State::Connected && !hal.isWifiConnected()) {
        hal.stopWifiStation();
        _state = State::Failed;
    }
    return _state;
}

const char* Connection::message() const
{
    switch (_state) {
        case State::NotSetUp:
            return "Set up Wi-Fi first";
        case State::Failed:
            return "No connection";
        default:
            return "Connecting...";
    }
}

}  // namespace common
