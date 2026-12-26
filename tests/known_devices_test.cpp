/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_lan_devices/known_devices.h>

using lan_devices::HardwareAddress;
using lan_devices::KnownDevices;

namespace {

HardwareAddress device(int number)
{
    return {2, 0, 0, 0, static_cast<std::uint8_t>(number >> 8), static_cast<std::uint8_t>(number)};
}

void testNew()
{
    KnownDevices known;
    CHECK(!known.knowsNetwork("Home"));
    CHECK(!known.isNew("Home", device(1)));

    known.learn("Home", {device(1), device(2)});
    CHECK(known.knowsNetwork("Home"));
    CHECK(!known.isNew("Home", device(1)));
    CHECK(known.isNew("Home", device(3)));
    CHECK(!known.isNew("Office", device(3)));

    // A device that is off now is still known later.
    known.learn("Home", {device(3)});
    CHECK(!known.isNew("Home", device(1)));
    CHECK(!known.isNew("Home", device(3)));
}

void testLimits()
{
    KnownDevices known;
    std::vector<HardwareAddress> many;
    for (int number = 0; number < static_cast<int>(KnownDevices::MaximumDevices) + 5; ++number) {
        many.push_back(device(number));
    }
    known.learn("Home", many);
    CHECK(known.isNew("Home", device(4)));
    CHECK(!known.isNew("Home", device(5)));

    // The one seen again is the last to be forgotten.
    for (const char* name : {"A", "B", "C"}) {
        known.learn(name, many);
    }
    known.learn("Home", many);
    known.learn("D", many);
    CHECK(known.knowsNetwork("Home"));
    CHECK(!known.knowsNetwork("A"));
    // It has to fit in the saved texts.
    CHECK(known.save().size() < 1700);
}

void testSave()
{
    KnownDevices known;
    known.learn("Home", {device(1), device(2)});
    known.learn("Empty", {});
    KnownDevices loaded;
    loaded.load(known.save());
    CHECK(loaded.save() == known.save());
    CHECK(!loaded.isNew("Home", device(2)));
    CHECK(loaded.isNew("Empty", device(2)));

    const std::string saved = known.save();
    for (std::size_t size = 0; size < saved.size(); ++size) {
        loaded.load(saved.substr(0, size));
    }
    for (const char* damaged : {"", "\n\n", "123", "0123456z", "0123456789", "ABCDEF01", "\xFF\xFF\xFF\xFF"}) {
        loaded.load(damaged);
        CHECK(loaded.save().empty());
    }
}

}  // namespace

int main()
{
    testNew();
    testLimits();
    testSave();
    return finish();
}
