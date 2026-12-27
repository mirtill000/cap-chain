/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

// What the small Bluetooth beacons of shops, museums and stations announce. No dependency on the hardware.
namespace ble {

struct Beacon {
    enum class Kind : std::uint8_t {
        None,
        IBeacon,
        AltBeacon,
        Eddystone,
    };

    struct Telemetry {
        // Zero when it has none.
        int millivolts = 0;
        std::optional<float> celsius;
        std::uint32_t packets = 0;
        std::uint32_t seconds = 0;
    };

    Kind kind = Kind::None;
    // Expected power at one meter, in dBm.
    std::optional<int> power;
    // An iBeacon has 16 bytes, an AltBeacon 20, an Eddystone 16 or none.
    std::array<std::uint8_t, 20> id = {};
    std::size_t idSize              = 0;
    // Of an iBeacon.
    int group  = 0;
    int number = 0;
    // The three frames of an Eddystone come one at a time.
    std::string url;
    std::optional<Telemetry> telemetry;
    // Its number changes and only the owner can recognize it.
    bool secret = false;
};

// Looks for the announcement of a beacon in the data of an advertising packet and adds what it says. False without one.
bool readBeacon(const std::uint8_t* data, std::size_t size, Beacon& beacon);

const char* kindName(const Beacon& beacon);
// In groups, such as 01234567-89AB-...
std::string idText(const Beacon& beacon);
// Meters, only as an idea: walls and people change it a lot.
std::optional<float> distance(const Beacon& beacon, int rssi);
std::string distanceText(const Beacon& beacon, int rssi);
// Two or three sentences in simple words.
std::string explain(const Beacon& beacon);

}  // namespace ble
