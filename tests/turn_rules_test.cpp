/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_your_turn/turn_rules.h>
#include <random>

using namespace your_turn;

namespace {

std::mt19937 generator{7};

std::uint32_t random(std::uint32_t limit)
{
    return std::uniform_int_distribution<std::uint32_t>(0, limit - 1)(generator);
}

void testOptions()
{
    Options options{7, 3, 0};
    CHECK(parse(serialize(options)) == options);
    for (const char* text : {"", "4", "1 2 3", "9 2 3", "3 4 0", "4 5 0", "4 1 0", "4 2 9", "4 2 -1", "a b c"}) {
        CHECK(parse(text) == Options{});
    }
    options = {4, 4, 0};
    changePlayers(options, -1);
    CHECK(options.players == 3 && options.teams == 3);
    changeTeams(options, 1);
    CHECK(options.teams == 3);
    changePlayers(options, -5);
    CHECK(options.players == MinimumPlayers && options.teams == MinimumTeams);
    changeLimit(options, -1);
    CHECK(options.limit == 0);
    CHECK(limitName(0) == "No limit" && limitName(45) == "45 s" && limitName(60) == "1 min" &&
          limitName(90) == "1 min 30 s");
}

void testTeams()
{
    for (int players = MinimumPlayers; players <= MaximumPlayers; ++players) {
        for (int teams = MinimumTeams; teams <= std::min(MaximumTeams, players); ++teams) {
            const auto result = makeTeams(players, teams, random);
            std::vector<int> seen(static_cast<std::size_t>(players), 0);
            for (const auto& team : result) {
                CHECK(static_cast<int>(team.size()) >= players / teams);
                CHECK(static_cast<int>(team.size()) <= (players + teams - 1) / teams);
                for (const int player : team) {
                    ++seen[static_cast<std::size_t>(player)];
                }
            }
            CHECK(static_cast<int>(result.size()) == teams);
            for (const int count : seen) {
                CHECK(count == 1);
            }
        }
    }
    // The first two players are together one time out of three.
    int together = 0;
    for (int count = 0; count < 30000; ++count) {
        for (const auto& team : makeTeams(4, 2, random)) {
            together += team[0] == 0 && team[1] == 1 ? 1 : 0;
        }
    }
    CHECK(together > 9600 && together < 10400);
}

void testDraw()
{
    Draw draw;
    std::vector<int> count(5, 0);
    std::uint32_t now = 0xFFFFF000U;
    for (int round = 0; round < 20000; ++round) {
        draw.start(5, now, random);
        CHECK(draw.running(now + Draw::Milliseconds - 1));
        now += Draw::Milliseconds;
        CHECK(!draw.running(now));
        ++count[static_cast<std::size_t>(draw.player(now))];
    }
    for (const int times : count) {
        CHECK(times > 3750 && times < 4250);
    }
    // It moves by one player at a time, and never back.
    draw.start(5, now, random);
    int before = draw.player(now);
    for (std::uint32_t time = 0; time <= Draw::Milliseconds; ++time) {
        const int player = draw.player(now + time);
        CHECK(player == before || player == (before + 1) % 5);
        before = player;
    }
    // With fewer players the light is still on one of them.
    draw.start(2, now + 9000, random);
    CHECK(draw.player(now + 9000) < 2);
}

void testClock()
{
    TurnClock clock;
    clock.start(3, 15);
    CHECK(!clock.back());
    for (int count = 0; count < 100; ++count) {
        clock.tick(100);
    }
    CHECK(clock.left() == 5000 && !clock.over());
    clock.togglePause();
    clock.tick(900);
    CHECK(clock.elapsed() == 10000);
    clock.next();
    CHECK(clock.player() == 1 && !clock.paused() && clock.left() == 15000);
    clock.tick(800);
    // A wrong press.
    CHECK(clock.back());
    CHECK(clock.player() == 0 && clock.elapsed() == 10800 && clock.total(0) == 10800 && clock.total(1) == 0);
    CHECK(!clock.back());
    // While the alarm rings.
    clock.tick(60000);
    CHECK(clock.elapsed() == 11800);
    for (int count = 0; count < 5; ++count) {
        clock.tick(1000);
    }
    CHECK(clock.over() && clock.left() == 0 && clock.total(0) == 16800);
    clock.next();
    clock.next();
    clock.next();
    CHECK(clock.player() == 0 && clock.total(0) == 16800 && !clock.over());

    clock.start(2, 0);
    clock.tick(1000);
    CHECK(!clock.over() && clock.players() == 2 && clock.total(1) == 0);
}

}  // namespace

int main()
{
    testOptions();
    testTeams();
    testDraw();
    testClock();
    return finish();
}
