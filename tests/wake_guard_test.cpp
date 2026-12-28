/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <hal/wake_guard.h>
#include <vector>

namespace {

struct Press {
    std::uint8_t buttons;
    std::uint32_t milliseconds;
};

// Whether some press got through. Read every few milliseconds, as the main loop does.
bool wakes(const std::vector<Press>& presses, std::uint32_t step = 4, std::uint32_t start = 0xFFFFFF00U)
{
    WakeGuard guard;
    guard.setGuarded(true);
    std::uint32_t now = start;
    bool passed       = false;
    for (const auto& press : presses) {
        for (std::uint32_t time = 0; time < press.milliseconds; time += step) {
            const auto result = guard.filter(press.buttons, now + time);
            CHECK(result == 0 || result == press.buttons);
            passed = passed || result != 0;
        }
        now += press.milliseconds;
    }
    return passed;
}

void testPocket()
{
    CHECK(wakes({{1, 100}, {0, 150}, {1, 100}}));
    CHECK(wakes({{2, 60}, {0, 60}, {2, 60}}) && wakes({{4, 400}, {0, 500}, {4, 100}}));
    // One press, short or long, never.
    CHECK(!wakes({{1, 100}, {0, 5000}}) && !wakes({{1, 20000}}));
    // Too slow, a long first one, two different buttons, two together.
    CHECK(!wakes({{1, 100}, {0, 900}, {1, 100}, {0, 900}, {1, 100}}));
    CHECK(!wakes({{1, 800}, {0, 150}, {1, 100}}));
    CHECK(!wakes({{1, 100}, {0, 150}, {2, 100}, {0, 150}, {4, 100}, {0, 150}, {1, 100}}));
    CHECK(!wakes({{3, 100}, {0, 150}, {3, 100}}) && !wakes({{1, 100}, {3, 100}, {0, 150}, {3, 100}}));
    CHECK(!wakes({{1, 100}, {3, 50}, {1, 50}, {0, 150}, {1, 100}, {0, 1000}}));
    // After a mistake the right gesture works.
    CHECK(wakes({{2, 100}, {0, 150}, {1, 100}, {0, 150}, {1, 100}}));
    CHECK(wakes({{1, 100}, {0, 900}, {1, 100}, {0, 150}, {1, 100}}));
}

void testBounce()
{
    // One press whose contacts bounce at both ends is still one.
    CHECK(!wakes({{1, 3}, {0, 2}, {1, 4}, {0, 3}, {1, 100}, {0, 4}, {1, 3}, {0, 2000}}, 1));
    CHECK(wakes({{1, 3}, {0, 2}, {1, 100}, {0, 4}, {1, 3}, {0, 150}, {1, 3}, {0, 2}, {1, 100}}, 1));
}

void testPassing()
{
    WakeGuard guard;
    CHECK(guard.filter(5, 10) == 5 && !guard.guarding());
    guard.filter(0, 20);
    guard.setGuarded(true);
    CHECK(guard.filter(1, 1000) == 0 && guard.guarding() && guard.ignored(1100) && !guard.ignored(9000));
    guard.filter(0, 1100);
    // The second one goes on while it is held, also when the display wakes meanwhile and sleeps again.
    CHECK(guard.filter(1, 1200) == 1 && !guard.ignored(1200) && !guard.guarding());
    guard.setGuarded(false);
    CHECK(guard.filter(1, 1300) == 1);
    guard.setGuarded(true);
    CHECK(guard.filter(1, 1900) == 1 && guard.filter(0, 2000) == 0);
    CHECK(guard.filter(1, 2100) == 0);
}

}  // namespace

int main()
{
    testPocket();
    testBounce();
    testPassing();
    return finish();
}
