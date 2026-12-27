/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_launcher/held_key.h>

using launcher::HeldKey;
using launcher::Key;

namespace {

// Holds a key for this long, from a time, and counts how often it opens something.
int hold(HeldKey& held, Key key, std::uint32_t from, std::uint32_t length)
{
    int fired = 0;
    for (std::uint32_t now = from; now < from + length; now += 20) {
        fired += held.update(key, true, now) ? 1 : 0;
    }
    return fired;
}

}  // namespace

int main()
{
    HeldKey held;
    // Down since before: it belongs to what was on the screen.
    CHECK(hold(held, Key::Ok, 0, 3000) == 0);
    CHECK(held.key() == Key::None);
    held.update(Key::None, false, 3000);

    // A short press shows nothing.
    CHECK(hold(held, Key::Ok, 3020, 240) == 0);
    CHECK(held.key() == Key::Ok && held.progress() == 0.0F);
    CHECK(!held.update(Key::None, false, 3280));

    // Let go too early.
    CHECK(hold(held, Key::Previous, 4000, 520) == 0);
    CHECK_NEAR(held.progress(), 0.5, 0.1);
    held.update(Key::None, false, 4540);
    CHECK(held.key() == Key::None && held.progress() == 0.0F);

    // Once, however long it lasts.
    CHECK(hold(held, Key::Next, 5000, 5000) == 1);
    held.update(Key::None, false, 10000);
    CHECK(hold(held, Key::Next, 10020, 800) == 1);
    held.update(Key::None, false, 11000);

    // A second button cancels it until all are released.
    CHECK(hold(held, Key::Ok, 12000, 400) == 0);
    CHECK(!held.update(Key::None, true, 12400));
    CHECK(hold(held, Key::Ok, 12420, 2000) == 0);
    held.update(Key::None, false, 15000);

    // Another screen came in between.
    CHECK(hold(held, Key::Ok, 16000, 300) == 0);
    CHECK(hold(held, Key::Ok, 20000, 2000) == 0);
    held.update(Key::None, false, 22000);

    // First seen a long time after the last update, as when the display slept.
    CHECK(hold(held, Key::Ok, 90000, 1000) == 1);
    return finish();
}
