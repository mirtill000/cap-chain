/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_blind_pilot/pilot_rules.h>
#include <cmath>
#include <deque>
#include <queue>
#include <random>

using namespace blind_pilot;

namespace {

constexpr float Step = 1.0F / 60.0F;
constexpr int Cell   = 5;
constexpr int Side   = 2 * static_cast<int>(SeaRadius) / Cell + 1;
std::mt19937 generator(3);

float far(const Vector& one, const Vector& other)
{
    return std::hypot(one.x - other.x, one.y - other.y);
}

Vector middleOf(int cell)
{
    return {static_cast<float>(cell % Side * Cell) - SeaRadius, static_cast<float>(cell / Side * Cell) - SeaRadius};
}

int cellOf(const Vector& place)
{
    const auto index = [](float value) {
        return std::clamp(static_cast<int>(std::lround((value + SeaRadius) / Cell)), 0, Side - 1);
    };
    return index(place.y) * Side + index(place.x);
}

// How far each cell is from the goal, without touching a mine. Empty cells are out of reach.
std::vector<int> paths(const Rules& rules, const Vector& goal, float margin)
{
    std::vector<int> steps(static_cast<std::size_t>(Side) * Side, -1);
    const auto free = [&](int cell) {
        const Vector place = middleOf(cell);
        if (std::hypot(place.x, place.y) > SeaRadius - SubRadius) {
            return false;
        }
        for (std::size_t mine = 0; mine < rules.mines().size(); ++mine) {
            const auto& item  = rules.mines()[mine];
            const float swing = std::hypot(item.swing.x, item.swing.y);
            if (!rules.exploded(mine) && far(item.anchor, place) < MineRadius + SubRadius + swing + margin) {
                return false;
            }
        }
        return true;
    };
    std::queue<int> next;
    next.push(cellOf(goal));
    steps[static_cast<std::size_t>(next.front())] = 0;
    while (!next.empty()) {
        const int cell = next.front();
        next.pop();
        for (const int turn : {-1, 1, -Side, Side}) {
            const int other = cell + turn;
            if (other < 0 || other >= Side * Side || (std::abs(turn) == 1 && other / Side != cell / Side) ||
                steps[static_cast<std::size_t>(other)] >= 0 || !free(other)) {
                continue;
            }
            steps[static_cast<std::size_t>(other)] = steps[static_cast<std::size_t>(cell)] + 1;
            next.push(other);
        }
    }
    return steps;
}

Vector goalOf(const Rules& chart)
{
    Vector goal = chart.port();
    float best  = 1e9F;
    for (std::size_t chest = 0; chest < chart.chests().size(); ++chest) {
        if (!chart.taken(chest) && far(chart.chests()[chest], chart.place()) < best) {
            best = far(chart.chests()[chest], chart.place());
            goal = chart.chests()[chest];
        }
    }
    return goal;
}

// The words of who has the chart: one of eight directions, or stop.
Vector say(const Rules& chart)
{
    for (const float margin : {5.0F, 1.0F}) {
        const auto steps = paths(chart, goalOf(chart), margin);
        const int here   = cellOf(chart.place());
        int best         = -1;
        int least        = 1 << 20;
        // Where to be in a moment, not at the next cell.
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = here % Side + dx, y = here / Side + dy;
                if (x < 0 || y < 0 || x >= Side || y >= Side) {
                    continue;
                }
                const int value = steps[static_cast<std::size_t>(y * Side + x)];
                if (value >= 0 && value < least) {
                    least = value;
                    best  = y * Side + x;
                }
            }
        }
        if (best >= 0) {
            const Vector to   = middleOf(best);
            const float angle = std::atan2(to.y - chart.place().y, to.x - chart.place().x);
            const float turn  = std::round(angle / 0.7853982F) * 0.7853982F;
            return {std::cos(turn), std::sin(turn)};
        }
    }
    return {};
}

void play(const char* name, int level, float talk, float pace, int lag)
{
    constexpr int Games = 120;
    int arrived = 0, sunk = 0, late = 0, mines = 0, chests = 0;
    double seconds = 0.0;
    for (std::uint32_t seed = 1; seed <= Games; ++seed) {
        Rules pilot, chart;
        pilot.start(seed * 97U, level, true);
        chart.start(seed * 97U, level, false);
        CHECK(pilot.mines().size() == chart.mines().size() && pilot.chests().size() == Chests);
        std::deque<std::pair<int, Vector>> words;
        std::deque<std::pair<int, Bytes>> news, states;
        Vector hand;
        int step = 0;
        for (; step < 60 * 130 && !(pilot.over() && chart.over()); ++step) {
            if (step % 18 == 0) {
                Vector word = say(chart);
                word        = {word.x * pace, word.y * pace};
                words.push_back({step + static_cast<int>(talk * 60.0F), word});
            }
            while (!words.empty() && words.front().first <= step) {
                hand = words.front().second;
                words.pop_front();
            }
            pilot.step(hand, Step);
            chart.step({}, Step);
            if (auto told = pilot.takeNews()) {
                news.push_back({step + lag, *told});
            }
            if (auto state = pilot.state(); step % 3 == 0 && !state.empty()) {
                states.push_back({step + lag, state});
            }
            while (!news.empty() && news.front().first <= step) {
                chart.receive(news.front().second);
                news.pop_front();
            }
            while (!states.empty() && states.front().first <= step) {
                if (generator() % 10U != 0) {
                    chart.receiveState(states.front().second);
                }
                states.pop_front();
            }
            if (!pilot.over()) {
                CHECK(far(pilot.place(), chart.place()) < 16.0F);
            }
            CHECK(std::hypot(pilot.place().x, pilot.place().y) <= SeaRadius);
        }
        CHECK(pilot.over() && chart.over());
        CHECK(pilot.arrived() == chart.arrived() && pilot.hull() == chart.hull());
        CHECK(pilot.chestsTaken() == chart.chestsTaken());
        arrived += pilot.arrived() ? 1 : 0;
        sunk += pilot.hull() == 0 ? 1 : 0;
        late += !pilot.arrived() && pilot.hull() > 0 ? 1 : 0;
        mines += HullPlates - pilot.hull();
        chests += pilot.chestsTaken();
        seconds += step / 60.0;
    }
    std::printf("%-10s level %d: %3d%% arrive, %3d%% sink, %3d%% late, %.1f mines hit, %.1f chests, %3.0f s\n", name,
                level, arrived * 100 / Games, sunk * 100 / Games, late * 100 / Games, double(mines) / Games,
                double(chests) / Games, seconds / Games);
}

void testSeas()
{
    for (int level = 0; level < 6; ++level) {
        std::size_t fewest = 99;
        for (std::uint32_t seed = 1; seed <= 400; ++seed) {
            Rules rules;
            rules.start(seed, level, true);
            fewest = std::min(fewest, rules.mines().size());
            CHECK(rules.mines().size() <= 24);
            // Everything can be reached without touching a mine.
            const auto steps = paths(rules, rules.place(), 0.0F);
            CHECK(steps[static_cast<std::size_t>(cellOf(rules.port()))] >= 0);
            for (const auto& chest : rules.chests()) {
                CHECK(steps[static_cast<std::size_t>(cellOf(chest))] >= 0);
            }
        }
        std::printf("level %d: at least %zu mines\n", level, fewest);
    }
}

void testFlare()
{
    Rules pilot, chart;
    pilot.start(4, 0, true);
    chart.start(4, 0, false);
    CHECK(pilot.flare() == 0);
    for (int count = 0; count < Flares; ++count) {
        CHECK(chart.flare() == Flared && chart.flare() == 0);
        CHECK(pilot.receive(*chart.takeNews()) == Flared && pilot.flareLeft() > 0.0F);
        for (int step = 0; step < 120; ++step) {
            pilot.step({}, Step);
            chart.step({}, Step);
        }
        CHECK(pilot.flareLeft() == 0.0F);
    }
    CHECK(chart.flare() == 0 && pilot.flares() == 0);
}

void testNonsense()
{
    for (const bool side : {true, false}) {
        Rules rules;
        rules.start(8, 2, side);
        for (int count = 0; count < 20000; ++count) {
            Bytes bytes(generator() % 12U);
            std::generate(bytes.begin(), bytes.end(), []() { return static_cast<std::uint8_t>(generator() % 256U); });
            rules.receive(bytes);
            rules.receiveState(bytes);
            rules.step({0.3F, -0.2F}, Step);
            if (rules.over()) {
                rules.start(8, 2, side);
            }
        }
        CHECK(std::isfinite(rules.place().x));
    }
}

}  // namespace

int main()
{
    testSeas();
    testFlare();
    testNonsense();
    play("quick", 0, 0.4F, 0.8F, 2);
    play("usual", 0, 0.9F, 0.6F, 2);
    play("usual", 2, 0.9F, 0.6F, 2);
    play("usual", 4, 0.9F, 0.6F, 6);
    play("slow", 0, 1.4F, 0.45F, 2);
    play("slow", 2, 1.4F, 0.45F, 2);
    return finish();
}
