/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ble_tracker.h"

namespace {

// Types of advertising data.
constexpr std::uint8_t SomeServices     = 0x02;
constexpr std::uint8_t AllServices      = 0x03;
constexpr std::uint8_t ServiceData      = 0x16;
constexpr std::uint8_t ManufacturerData = 0xFF;

constexpr std::uint16_t Apple = 0x004C;
// A Find My device announcing its key to the phones around, away from its owner.
constexpr std::uint8_t FindMyType   = 0x12;
constexpr std::uint8_t FindMyLength = 0x19;

constexpr std::uint16_t EddystoneService = 0xFEAA;
constexpr std::uint8_t FindHubFrame      = 0x40;
// The same with the protection against unwanted tracking, turned on away from the owner.
constexpr std::uint8_t FindHubAwayFrame = 0x41;

constexpr std::uint16_t SmartTagService = 0xFD5A;
constexpr std::uint16_t CommonService   = 0xFCB2;

std::uint16_t read16(const std::uint8_t* data)
{
    return static_cast<std::uint16_t>(data[0] | data[1] << 8U);
}

bool isTile(std::uint16_t service)
{
    return service == 0xFEED || service == 0xFEEC || service == 0xFD84;
}

TrackerInfo fromServiceData(const std::uint8_t* data, std::size_t size)
{
    const std::uint16_t service = read16(data);
    if (service == EddystoneService && size > 2 && (data[2] == FindHubFrame || data[2] == FindHubAwayFrame)) {
        return {BleTracker::FindHub, data[2] == FindHubAwayFrame ? TrackerOwner::Away : TrackerOwner::Unknown};
    }
    if (service == SmartTagService) {
        // Its state is not documented: nothing is said about the owner.
        return {BleTracker::SmartTag, TrackerOwner::Unknown};
    }
    if (service == CommonService && size > 3) {
        // Network, then a bit set near the owner.
        return {BleTracker::Other, (data[3] & 1U) != 0 ? TrackerOwner::Near : TrackerOwner::Away};
    }
    return {isTile(service) ? BleTracker::Tile : BleTracker::None, TrackerOwner::Unknown};
}

}  // namespace

TrackerInfo recognizeTracker(const std::uint8_t* data, std::size_t size)
{
    std::size_t offset = 0;
    // Each field is its length, its type and its content.
    while (offset + 1 < size && data[offset] != 0 && offset + 1 + data[offset] <= size) {
        const std::size_t count     = data[offset] - 1U;
        const std::uint8_t type     = data[offset + 1];
        const std::uint8_t* content = data + offset + 2;
        offset += 1U + data[offset];
        if (type == ManufacturerData && count >= 4 + FindMyLength && read16(content) == Apple &&
            content[2] == FindMyType && content[3] == FindMyLength) {
            return {BleTracker::FindMy, TrackerOwner::Away};
        }
        if (type == ServiceData && count >= 2) {
            const TrackerInfo info = fromServiceData(content, count);
            if (info.tracker != BleTracker::None) {
                return info;
            }
        }
        if (type == SomeServices || type == AllServices) {
            for (std::size_t index = 0; index + 1 < count; index += 2) {
                if (isTile(read16(content + index))) {
                    return {BleTracker::Tile, TrackerOwner::Unknown};
                }
            }
        }
    }
    return {};
}
