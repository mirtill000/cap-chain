/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_marble_maze/marble_rules.h>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace marble;

namespace {

// Rolls along the way, from the middle of a cell to the next, and keeps away from the holes.
struct Player {
    float pace;
    std::size_t next = 1;
    std::vector<Cell> way;
    int mazes = -1;
    bool key  = false;

    void look(const Rules& rules)
    {
        mazes = rules.solved();
        key   = rules.keyTaken();
        next  = 1;
        way   = rules.wayBetween(cellOf(rules), key ? rules.goalCell() : rules.keyCell());
    }
    static Cell cellOf(const Rules& rules)
    {
        const auto at = [&rules](float place) {
            return std::clamp(static_cast<int>(place / rules.cellSize()), 0, rules.cells() - 1);
        };
        return {at(rules.marble().x), at(rules.marble().y)};
    }
    Point tilt(const Rules& rules)
    {
        if (next >= way.size()) {
            next = way.size() - 1;
        }
        const auto target = [&](std::size_t index) {
            Point place = rules.middleOf(way[index]);
            for (const auto& hole : rules.holes()) {
                const float dx = place.x - hole.x, dy = place.y - hole.y;
                const float away = std::hypot(dx, dy);
                if (away > 0.5F && away < rules.cellSize() * 0.5F) {
                    const float most = rules.cellSize() / 2.0F - HalfWall - rules.radius() - 0.3F;
                    place.x += dx / away * most;
                    place.y += dy / away * most;
                }
            }
            return place;
        };
        Point goal = target(next);
        if (std::hypot(goal.x - rules.marble().x, goal.y - rules.marble().y) < 4.0F && next + 1 < way.size()) {
            goal = target(++next);
        }
        const float dx = goal.x - rules.marble().x, dy = goal.y - rules.marble().y;
        const float away = std::max(1.0F, std::hypot(dx, dy));
        const float fast = std::min(pace, away * 6.0F);
        return {std::clamp((dx / away * fast - rules.speed().x) * 0.012F, -0.5F, 0.5F),
                std::clamp((dy / away * fast - rules.speed().y) * 0.012F, -0.5F, 0.5F)};
    }
};

void play(const char* name, Level level, float pace)
{
    std::vector<int> scores;
    int falls = 0, mazes = 0, steps = 0;
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        Rules rules;
        rules.start(seed * 7919U, level);
        Player player{pace, 1, {}, -1, false};
        // Whoever never ends stops here.
        for (int step = 0; step < 30000 && !rules.over(); ++step) {
            if (player.mazes != rules.solved() || player.key != rules.keyTaken()) {
                player.look(rules);
            }
            const auto tilt   = player.tilt(rules);
            const auto events = rules.step(tilt.x, tilt.y);
            ++steps;
            if ((events & Fell) != 0) {
                ++falls;
                player.mazes = -1;
            }
            if (rules.fallen() > 0.0F) {
                player.mazes = -1;
            }
            CHECK(rules.marble().x > 0.0F && rules.marble().x < FieldSize && rules.marble().y > 0.0F &&
                  rules.marble().y < FieldSize);
        }
        mazes += rules.solved();
        scores.push_back(rules.score());
    }
    std::sort(scores.begin(), scores.end());
    std::printf("%-14s points %3d, from %d to %d, %.1f s for a maze, %.1f falls in a game\n", name, scores[20],
                scores.front(), scores.back(), steps / 100.0 / std::max(1, mazes), falls / 40.0);
}

// Whether the marble can go there without falling, over places that are one pixel apart.
bool canRoll(const Rules& rules, const Point& from, const Point& to)
{
    constexpr int Side = static_cast<int>(FieldSize);
    std::vector<char> free(static_cast<std::size_t>(Side * Side), 1);
    const auto index = [](int x, int y) { return static_cast<std::size_t>(y * Side + x); };
    const float r    = rules.radius();
    for (const auto& wall : rules.walls()) {
        for (int y = std::max(0, static_cast<int>(wall.top - r)); y < std::min<float>(Side, wall.bottom + r + 1.0F);
             ++y) {
            for (int x = std::max(0, static_cast<int>(wall.left - r)); x < std::min<float>(Side, wall.right + r + 1.0F);
                 ++x) {
                const float dx = x - std::clamp(static_cast<float>(x), wall.left, wall.right);
                const float dy = y - std::clamp(static_cast<float>(y), wall.top, wall.bottom);
                if (std::hypot(dx, dy) < r) {
                    free[index(x, y)] = 0;
                }
            }
        }
    }
    for (const auto& hole : rules.holes()) {
        for (int y = 0; y < Side; ++y) {
            for (int x = 0; x < Side; ++x) {
                if (std::hypot(x - hole.x, y - hole.y) < rules.holeRadius() + 0.7F) {
                    free[index(x, y)] = 0;
                }
            }
        }
    }
    std::vector<std::pair<int, int>> queue{{static_cast<int>(from.x), static_cast<int>(from.y)}};
    for (std::size_t at = 0; at < queue.size(); ++at) {
        const auto [x, y] = queue[at];
        if (std::hypot(x - to.x, y - to.y) < 2.0F) {
            return true;
        }
        for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const int nx = x + dx, ny = y + dy;
            if (nx >= 0 && ny >= 0 && nx < Side && ny < Side && free[index(nx, ny)] != 0) {
                free[index(nx, ny)] = 0;
                queue.emplace_back(nx, ny);
            }
        }
    }
    return false;
}

void testMazes()
{
    std::set<std::string> seen;
    int kinds[3] = {}, keys = 0, dark = 0, holes = 0, mazes = 0;
    for (const Level level : {Level::Normal, Level::Hard}) {
        for (std::uint32_t seed = 1; seed <= 30; ++seed) {
            Rules rules;
            rules.start(seed * 104729U, level);
            Player player{200.0F, 1, {}, -1, false};
            int before = -1;
            for (int step = 0; step < 30000 && !rules.over(); ++step) {
                if (rules.solved() != before) {
                    before = rules.solved();
                    ++mazes;
                    ++kinds[static_cast<int>(rules.carving())];
                    keys += rules.hasKey() ? 1 : 0;
                    dark += rules.dark() ? 1 : 0;
                    holes += static_cast<int>(rules.holes().size());
                    std::string text;
                    for (const auto& wall : rules.walls()) {
                        text +=
                            std::to_string(static_cast<int>(wall.left * 7.0F + wall.top * 1000.0F + wall.right)) + " ";
                    }
                    seen.insert(text);
                    // Every cell can be reached, and no hole closes the way.
                    for (int cell = 0; cell < rules.cells() * rules.cells(); ++cell) {
                        CHECK(!rules.wayBetween({0, 0}, {cell % rules.cells(), cell / rules.cells()}).empty());
                    }
                    if (seed <= 12) {
                        const Point first = rules.hasKey() ? rules.key() : rules.goal();
                        CHECK(canRoll(rules, rules.marble(), first) && canRoll(rules, first, rules.goal()));
                    }
                    const auto way = rules.wayBetween(rules.startCell(), rules.goalCell());
                    CHECK(static_cast<int>(way.size()) >= rules.cells());
                    for (const auto& hole : rules.holes()) {
                        for (const auto& cell : way) {
                            const Point middle = rules.middleOf(cell);
                            CHECK(std::hypot(hole.x - middle.x, hole.y - middle.y) > rules.holeRadius());
                        }
                    }
                }
                if (player.mazes != rules.solved() || player.key != rules.keyTaken() || rules.fallen() > 0.0F) {
                    player.look(rules);
                }
                const auto tilt = player.tilt(rules);
                rules.step(tilt.x, tilt.y);
            }
        }
    }
    std::printf("%d mazes, %d different, kinds %d %d %d, %d keys, %d dark, %d holes\n", mazes,
                static_cast<int>(seen.size()), kinds[0], kinds[1], kinds[2], keys, dark, holes);
    // Nearly all: two small ones can be equal.
    CHECK(static_cast<int>(seen.size()) > mazes * 99 / 100);
    CHECK(kinds[0] > 0 && kinds[1] > 0 && kinds[2] > 0 && keys > 0 && dark > 0 && holes > 0);
}

void testEnd()
{
    Rules rules;
    rules.start(5, Level::Normal);
    int steps = 0;
    while (!rules.over()) {
        const auto events = rules.step(0.0F, 0.0F);
        ++steps;
        CHECK(((events & Ended) != 0) == rules.over());
    }
    CHECK(steps == 4500 && rules.step(0.3F, 0.3F) == NoEvent && rules.score() == 0);
}

}  // namespace

int main()
{
    testEnd();
    testMazes();
    for (const float pace : {60.0F, 90.0F, 130.0F}) {
        const std::string speed = std::to_string(static_cast<int>(pace));
        play(("normal, " + speed).c_str(), Level::Normal, pace);
        play(("hard, " + speed).c_str(), Level::Hard, pace);
    }
    return finish();
}
