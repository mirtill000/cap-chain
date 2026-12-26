/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/particles/particles.h>

int main()
{
    particles::Particles<32> dots;
    const auto alive = [&dots]() {
        int count = 0;
        for (const auto& item : dots.items()) {
            count += item.alive() ? 1 : 0;
        }
        return count;
    };
    CHECK(alive() == 0);
    dots.burst(100, 100, 20, 80, 0.5F, 3, 0xFF0000, 1);
    CHECK(alive() == 20);
    // Never more than the fixed number, and the new ones are kept.
    dots.burst(50, 50, 30, 80, 0.5F, 3, 0x00FF00, 0);
    CHECK(alive() == 32);
    int green = 0;
    for (const auto& item : dots.items()) {
        green += item.color == 0x00FF00 ? 1 : 0;
        CHECK_NEAR(std::hypot(item.speedX, item.speedY), 56.0, 24.1);
    }
    CHECK(green == 30);
    for (int step = 0; step < 40; ++step) {
        dots.step(1.0F / 60.0F, 100.0F, 1.0F);
        for (const auto& item : dots.items()) {
            CHECK(item.currentRadius() <= 3.0F && std::isfinite(item.x + item.y));
        }
    }
    CHECK(alive() == 0);
    return finish();
}
