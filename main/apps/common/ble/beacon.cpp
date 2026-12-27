/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "beacon.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ble {

namespace {

constexpr std::uint8_t ServiceData      = 0x16;
constexpr std::uint8_t ManufacturerData = 0xFF;

int read16(const std::uint8_t* data)
{
    return data[0] << 8 | data[1];
}

std::uint32_t read32(const std::uint8_t* data)
{
    return static_cast<std::uint32_t>(read16(data)) << 16U | static_cast<std::uint32_t>(read16(data + 2));
}

int readPower(std::uint8_t value)
{
    return static_cast<std::int8_t>(value);
}

void setId(Beacon& beacon, const std::uint8_t* data, std::size_t size)
{
    std::copy_n(data, size, beacon.id.begin());
    beacon.idSize = size;
}

bool readManufacturer(const std::uint8_t* data, std::size_t size, Beacon& beacon)
{
    // Apple, proximity beacon, 21 bytes.
    if (size >= 25 && data[0] == 0x4C && data[1] == 0x00 && data[2] == 0x02 && data[3] == 0x15) {
        beacon.kind = Beacon::Kind::IBeacon;
        setId(beacon, data + 4, 16);
        beacon.group  = read16(data + 20);
        beacon.number = read16(data + 22);
        beacon.power  = readPower(data[24]);
        return true;
    }
    if (size >= 26 && data[2] == 0xBE && data[3] == 0xAC) {
        beacon.kind = Beacon::Kind::AltBeacon;
        setId(beacon, data + 4, 20);
        beacon.power = readPower(data[24]);
        return true;
    }
    return false;
}

std::string readUrl(const std::uint8_t* data, std::size_t size)
{
    constexpr std::array<const char*, 4> Starts = {"http://www.", "https://www.", "http://", "https://"};
    constexpr std::array<const char*, 14> Ends  = {".com/", ".org/", ".edu/", ".net/", ".info/", ".biz/", ".gov/",
                                                   ".com",  ".org",  ".edu",  ".net",  ".info",  ".biz",  ".gov"};
    if (size < 2 || data[0] >= Starts.size()) {
        return {};
    }
    std::string url = Starts[data[0]];
    for (std::size_t index = 1; index < size; ++index) {
        const std::uint8_t value = data[index];
        if (value < Ends.size()) {
            url += Ends[value];
        } else if (value > ' ' && value < 0x7F) {
            url += static_cast<char>(value);
        } else {
            return {};
        }
    }
    return url;
}

bool readEddystone(const std::uint8_t* data, std::size_t size, Beacon& beacon)
{
    // Its power is that at no distance: 41 dBm are lost in the first meter.
    constexpr int FirstMeter = 41;
    if (size < 2) {
        return false;
    }
    if (data[0] == 0x00 && size >= 18) {
        setId(beacon, data + 2, 16);
        beacon.power = readPower(data[1]) - FirstMeter;
    } else if (data[0] == 0x10) {
        const std::string url = readUrl(data + 2, size - 2);
        if (url.empty()) {
            return false;
        }
        beacon.url   = url;
        beacon.power = readPower(data[1]) - FirstMeter;
    } else if (data[0] == 0x20 && data[1] == 0x00 && size >= 14) {
        Beacon::Telemetry telemetry;
        telemetry.millivolts = read16(data + 2);
        if (const int temperature = static_cast<std::int16_t>(read16(data + 4)); temperature != -0x8000) {
            telemetry.celsius = static_cast<float>(temperature) / 256.0F;
        }
        telemetry.packets = read32(data + 6);
        telemetry.seconds = read32(data + 10) / 10;
        beacon.telemetry  = telemetry;
    } else if (data[0] == 0x30 && size >= 10) {
        beacon.secret = true;
        beacon.power  = readPower(data[1]) - FirstMeter;
    } else {
        return false;
    }
    beacon.kind = Beacon::Kind::Eddystone;
    return true;
}

}  // namespace

bool readBeacon(const std::uint8_t* data, std::size_t size, Beacon& beacon)
{
    bool found = false;
    // Each part has its length, its type and its content.
    for (std::size_t start = 0; start + 1 < size;) {
        const std::size_t length = data[start];
        if (length == 0 || start + 1 + length > size) {
            break;
        }
        const std::uint8_t* content = data + start + 2;
        const std::size_t count     = length - 1;
        if (data[start + 1] == ManufacturerData) {
            found = readManufacturer(content, count, beacon) || found;
        } else if (data[start + 1] == ServiceData && count >= 2 && content[0] == 0xAA && content[1] == 0xFE) {
            found = readEddystone(content + 2, count - 2, beacon) || found;
        }
        start += length + 1;
    }
    return found;
}

const char* kindName(const Beacon& beacon)
{
    switch (beacon.kind) {
        case Beacon::Kind::IBeacon:
            return "iBeacon";
        case Beacon::Kind::AltBeacon:
            return "AltBeacon";
        case Beacon::Kind::Eddystone:
            return "Eddystone";
        default:
            return "";
    }
}

std::string idText(const Beacon& beacon)
{
    std::string text;
    for (std::size_t index = 0; index < beacon.idSize; ++index) {
        if (index == 4 || index == 6 || index == 8 || index == 10 || index == 16) {
            text += '-';
        }
        char digits[3] = {};
        std::snprintf(digits, sizeof(digits), "%02X", beacon.id[index]);
        text += digits;
    }
    return text;
}

std::optional<float> distance(const Beacon& beacon, int rssi)
{
    if (!beacon.power || rssi >= 0) {
        return std::nullopt;
    }
    // Between open space, 20, and rooms with furniture, 30.
    constexpr float Loss = 24.0F;
    return std::pow(10.0F, static_cast<float>(*beacon.power - rssi) / Loss);
}

std::string distanceText(const Beacon& beacon, int rssi)
{
    const auto meters = distance(beacon, rssi);
    if (!meters) {
        return "Unknown";
    }
    if (*meters < 1.0F) {
        return "Under 1 m";
    }
    if (*meters > 20.0F) {
        return "Over 20 m";
    }
    return "About " + std::to_string(static_cast<int>(std::lround(*meters))) + " m";
}

std::string explain(const Beacon& beacon)
{
    std::string text;
    if (!beacon.url.empty()) {
        text = "It offers this address to who is near. Open it only if you trust the place.";
    } else if (beacon.secret) {
        text = "Its number keeps changing: only its owner can recognize it.";
    } else if (beacon.idSize > 0) {
        text = "It repeats a number, so that an app can tell where you are. It only talks: it does not see you.";
    } else {
        text = "It reports its own status.";
    }
    if (beacon.telemetry) {
        char part[64]     = {};
        const auto& state = *beacon.telemetry;
        if (state.millivolts > 0) {
            std::snprintf(part, sizeof(part), " Battery %.1f V.", static_cast<double>(state.millivolts) / 1000.0);
            text += part;
        }
        if (state.celsius) {
            std::snprintf(part, sizeof(part), " It feels %.0f degrees.", static_cast<double>(*state.celsius));
            text += part;
        }
        if (state.seconds >= 86400) {
            text += " On for " + std::to_string(state.seconds / 86400) + " days.";
        }
    }
    return text;
}

}  // namespace ble
