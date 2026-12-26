/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <memory>

namespace debugger {

enum class BatteryPowerSource : std::uint8_t {
    Unknown = 0,
    Battery,
    TypeC,
    Chain,
};

enum class WifiSignal : std::uint8_t {
    Off = 0,
    Low,
    Medium,
    High,
    Failed,
};

struct StatusState {
    int level                       = 75;
    std::uint16_t voltage_mv        = 3975;
    std::uint16_t input_voltage_mv  = 5000;
    BatteryPowerSource power_source = BatteryPowerSource::TypeC;
    bool charging                   = true;
    bool charging_enabled           = true;
    WifiSignal wifi_signal          = WifiSignal::Off;
};

struct ImuState {
    float accel_x = 0.0f;
    float accel_y = 0.0f;
    float accel_z = 1.0f;
    float gyro_x  = 0.0f;
    float gyro_y  = 0.0f;
    float gyro_z  = 0.0f;
};

enum class ButtonId : std::uint8_t {
    Power = 0,
    A,
    B,
    C,
};

struct ButtonUpdate {
    ButtonId button = ButtonId::Power;
    bool pressed    = false;
};

class DebuggerReceiver {
public:
    DebuggerReceiver();
    ~DebuggerReceiver();

    DebuggerReceiver(const DebuggerReceiver&)            = delete;
    DebuggerReceiver& operator=(const DebuggerReceiver&) = delete;

    void start();
    bool consumeStatusState(StatusState& state);
    bool consumeImuState(ImuState& state);
    bool consumeButtonUpdate(ButtonUpdate& update);

private:
    class Impl;
    std::unique_ptr<Impl> _impl;
};

}  // namespace debugger
