/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/ble/beacon.h>
#include <apps/common/motion_game/random.h>
#include <vector>

using ble::Beacon;
using Bytes = std::vector<std::uint8_t>;

namespace {

bool read(const Bytes& packet, Beacon& beacon)
{
    return ble::readBeacon(packet.data(), packet.size(), beacon);
}

void testKinds()
{
    const Bytes apple = {0x02, 0x01, 0x06, 0x1A, 0xFF, 0x4C, 0x00, 0x02, 0x15, 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB,
                         0xCD, 0xEF, 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x01, 0x02, 0x00, 0x07, 0xC5};
    Beacon beacon;
    CHECK(read(apple, beacon));
    CHECK(beacon.kind == Beacon::Kind::IBeacon && beacon.group == 258 && beacon.number == 7);
    CHECK(beacon.power == -59);
    CHECK(ble::idText(beacon) == "01234567-89AB-CDEF-0123-456789ABCDEF");
    CHECK(ble::distanceText(beacon, -59) == "About 1 m");
    CHECK(ble::distanceText(beacon, -40) == "Under 1 m");
    CHECK(ble::distanceText(beacon, -99) == "Over 20 m");

    Bytes alt = {0x1B, 0xFF, 0x18, 0x01, 0xBE, 0xAC};
    alt.insert(alt.end(), 20, 0x5A);
    alt.push_back(0xC0);
    alt.push_back(0);
    beacon = {};
    CHECK(read(alt, beacon) && beacon.kind == Beacon::Kind::AltBeacon && beacon.idSize == 20 && beacon.power == -64);

    // The frames of an Eddystone are put together.
    beacon = {};
    CHECK(read({0x0A, 0x16, 0xAA, 0xFE, 0x10, 0xEB, 0x01, 'c', 'a', 'p', 0x07}, beacon));
    CHECK(beacon.kind == Beacon::Kind::Eddystone && beacon.url == "https://www.cap.com" && beacon.power == -62);
    CHECK(
        read({0x11, 0x16, 0xAA, 0xFE, 0x20, 0x00, 0x0B, 0xB8, 0xFE, 0x80, 0, 0, 0, 9, 0x00, 0x1A, 0x5E, 0x00}, beacon));
    CHECK(beacon.url == "https://www.cap.com" && beacon.telemetry->millivolts == 3000);
    CHECK_NEAR(*beacon.telemetry->celsius, -1.5, 0.01);
    CHECK(beacon.telemetry->packets == 9 && beacon.telemetry->seconds == 172800);
    CHECK(ble::explain(beacon).find("On for 2 days") != std::string::npos);
    beacon = {};
    CHECK(read({0x0D, 0x16, 0xAA, 0xFE, 0x30, 0xEB, 1, 2, 3, 4, 5, 6, 7, 8}, beacon) && beacon.secret);
}

void testOthers()
{
    Beacon beacon;
    // Another message of Apple, an empty packet, a wrong length and an address with strange characters.
    CHECK(!read({0x07, 0xFF, 0x4C, 0x00, 0x10, 0x02, 0x0B, 0x00}, beacon));
    CHECK(!read({}, beacon));
    CHECK(!read({0x1A, 0xFF, 0x4C, 0x00, 0x02, 0x15}, beacon));
    CHECK(!read({0x08, 0x16, 0xAA, 0xFE, 0x10, 0xEB, 0x01, 'c', 0x1B}, beacon));
    CHECK(beacon.kind == Beacon::Kind::None && beacon.url.empty());
    CHECK(ble::distanceText(beacon, -50) == "Unknown");

    motion_game::Random random(9);
    for (int count = 0; count < 200000; ++count) {
        Bytes packet(static_cast<std::size_t>(random.between(0.0F, 31.9F)));
        for (auto& value : packet) {
            value = static_cast<std::uint8_t>(random.between(0.0F, 255.9F));
        }
        if (packet.size() > 5) {
            const bool apple = count % 2 == 0;
            packet[0]        = static_cast<std::uint8_t>(packet.size() - 1);
            packet[1]        = apple ? 0xFF : 0x16;
            packet[2]        = apple ? 0x4C : 0xAA;
            packet[3]        = apple ? 0x00 : 0xFE;
        }
        Beacon any;
        read(packet, any);
        CHECK(any.idSize <= any.id.size() && any.url.size() < 200);
    }
}

}  // namespace

int main()
{
    testKinds();
    testOthers();
    return finish();
}
