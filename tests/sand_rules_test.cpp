/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_sand_art/sand_rules.h>
#include <cmath>
#include <memory>

using namespace sand_art;

namespace {

int count(const Rules& rules)
{
    int grains = 0;
    for (int y = 0; y < GridSize; ++y) {
        grains += static_cast<int>(
            std::count_if(rules.row(y), rules.row(y) + GridSize, [](std::uint8_t cell) { return cell != 0; }));
    }
    return grains;
}

struct Middle {
    float x = 0.0F;
    float y = 0.0F;
};

Middle middle(const Rules& rules)
{
    Middle place;
    int grains = 0;
    for (int y = 0; y < GridSize; ++y) {
        for (int x = 0; x < GridSize; ++x) {
            if (rules.row(y)[x] != 0) {
                place.x += static_cast<float>(x);
                place.y += static_cast<float>(y);
                ++grains;
            }
        }
    }
    return {place.x / static_cast<float>(grains), place.y / static_cast<float>(grains)};
}

void run(Rules& rules, int steps)
{
    for (int step = 0; step < steps; ++step) {
        rules.step();
        CHECK(rules.grains() == count(rules));
    }
}

void falls()
{
    // To each side, and from any side to any other.
    for (int from = 0; from < 16; ++from) {
        auto rules         = std::make_unique<Rules>();
        const float before = static_cast<float>(from) * 0.3926991F;
        rules->start(static_cast<std::uint32_t>(from) + 1U);
        rules->setGravity(std::cos(before), std::sin(before));
        run(*rules, 60);
        rules->pour(true);
        run(*rules, 240);
        rules->pour(false);
        const int grains = rules->grains();
        CHECK(grains > 400);
        run(*rules, 400);
        CHECK(rules->still());
        for (int turn = 0; turn < 32; turn += 5) {
            const float angle = static_cast<float>(turn) * 0.3926991F;
            rules->setGravity(0.8F * std::cos(angle), 0.8F * std::sin(angle));
            run(*rules, 600);
            CHECK(rules->still());
            // None is lost, and all are down.
            CHECK(rules->grains() == grains);
            const auto place = middle(*rules);
            const float down = (place.x - 59.5F) * std::cos(angle) + (place.y - 59.5F) * std::sin(angle);
            const float side = (place.x - 59.5F) * std::sin(angle) - (place.y - 59.5F) * std::cos(angle);
            // Leaning less than about 36 degrees the sand holds on a flat side; in a corner it cannot.
            CHECK(down > (turn % 2 == 0 ? 36.0F : 22.0F));
            CHECK(turn % 4 != 2 || std::abs(side) < 40.0F);
        }
    }
}

void aims()
{
    // The right side lower: the sand comes from the left part of the upper side.
    Rules rules;
    rules.start(5);
    rules.setGravity(0.0F, 0.9F);
    run(rules, 120);
    CHECK_NEAR(rules.spoutX(), 60.0, 0.5);
    CHECK_NEAR(rules.spoutY(), 0.0, 0.5);
    rules.setGravity(0.3F, 0.85F);
    run(rules, 120);
    CHECK(rules.spoutX() < 35.0F && rules.spoutX() > 5.0F);
    CHECK_NEAR(rules.spoutY(), 0.0, 0.5);
    for (int angle = 0; angle < 360; ++angle) {
        rules.setGravity(std::cos(static_cast<float>(angle) / 57.3F), std::sin(static_cast<float>(angle) / 57.3F));
        run(rules, 2);
        CHECK(rules.spoutX() >= -0.01F && rules.spoutX() <= 120.01F && rules.spoutY() >= -0.01F &&
              rules.spoutY() <= 120.01F);
    }
}

void fillsAndEmpties()
{
    auto rules = std::make_unique<Rules>();
    rules->start(9);
    // Lying flat nothing comes out.
    rules->setGravity(0.05F, 0.05F);
    rules->pour(true);
    run(*rules, 100);
    CHECK(rules->grains() == 0 && rules->flat());
    int steps = 0;
    rules->setGravity(0.1F, 1.0F);
    std::uint8_t events = NoEvent;
    while ((events & Blocked) == 0 && steps < 20000) {
        // A full picture needs more than one place to pour from.
        rules->setGravity(std::sin(static_cast<float>(steps) / 200.0F) * 0.5F, 1.0F);
        rules->chooseColor(steps % 100 == 0 ? 1 : 0);
        events = rules->step();
        ++steps;
    }
    std::printf("full after %.0f s, %d grains\n", static_cast<double>(steps) / 60.0, rules->grains());
    CHECK(!rules->pouring());
    CHECK(rules->grains() > 9000 && rules->grains() <= GridSize * GridSize);
    CHECK(steps > 1500 && steps < 9000);
    rules->shake();
    CHECK(!rules->still());
    events = NoEvent;
    for (int step = 0; step < 40; ++step) {
        events |= rules->step();
    }
    CHECK((events & Emptied) != 0);
    CHECK(rules->grains() == 0 && count(*rules) == 0);
    rules->shake();
    CHECK(!rules->shaking());
    for (int turn = 0; turn < ColorCount; ++turn) {
        rules->chooseColor(-1);
        CHECK(rules->color() >= 0 && rules->color() < ColorCount);
    }
}

}  // namespace

int main()
{
    falls();
    aims();
    fillsAndEmpties();
    return finish();
}
