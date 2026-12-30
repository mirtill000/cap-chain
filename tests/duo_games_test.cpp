/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_duel/duel_rules.h>
#include <apps/app_pet_visit/visit_rules.h>
#include <apps/app_ring_pong/ring_rules.h>
#include <apps/app_sea_battle/sea_rules.h>
#include <cmath>
#include <deque>
#include <random>
#include <utility>
#include <vector>

namespace {

std::mt19937 generator(11);

// Keeps the order, as the link does.
template <typename Item>
struct Mail {
    std::deque<std::pair<int, Item>> items;

    void put(int now, int delay, Item item)
    {
        items.push_back({std::max(now + delay, items.empty() ? 0 : items.back().first), std::move(item)});
    }
    bool take(int now, Item& item)
    {
        if (items.empty() || items.front().first > now) {
            return false;
        }
        item = std::move(items.front().second);
        items.pop_front();
        return true;
    }
};

void testDuel()
{
    int wins[2] = {}, early = 0, ties = 0;
    for (std::uint32_t seed = 1; seed <= 300; ++seed) {
        duel::Rules rules[2];
        Mail<duel::Shot> mail[2];
        const int lag          = static_cast<int>(generator() % 80U);
        const int start        = static_cast<int>(generator() % 60U);
        std::uint32_t press[2] = {};
        for (int now = 0; now < 400000; now += 4) {
            for (int side = 0; side < 2; ++side) {
                const auto time = static_cast<std::uint32_t>(now) + 0xFFFFFF00U;
                if (now / 4 == side * start / 4) {
                    rules[side].start(seed, time);
                }
                if (now < side * start) {
                    continue;
                }
                duel::Shot shot;
                while (mail[side].take(now, shot)) {
                    rules[side].receive(shot);
                }
                const auto events = rules[side].update(time);
                if ((events & duel::Fire) != 0) {
                    rules[side].shown(time + 6);
                    // The second one is slower.
                    press[side] = time + 180U + static_cast<std::uint32_t>(side) * 40U + generator() % 160U;
                }
                if ((events & duel::Decoy) != 0 && generator() % 4U == 0) {
                    rules[side].press(time);
                    ++early;
                }
                if (rules[side].phase() == duel::Phase::Signal && static_cast<std::int32_t>(time - press[side]) >= 0) {
                    rules[side].press(press[side]);
                }
                if ((events & duel::Settled) != 0) {
                    ties += rules[side].winner() == 0 ? 1 : 0;
                }
                if (const auto told = rules[side].takeShot()) {
                    mail[1 - side].put(now, lag, *told);
                }
            }
        }
        CHECK(rules[0].phase() == duel::Phase::Over && rules[1].phase() == duel::Phase::Over);
        CHECK(rules[0].points() == rules[1].theirPoints() && rules[1].points() == rules[0].theirPoints());
        CHECK(std::max(rules[0].points(), rules[1].points()) == duel::PointsToWin &&
              rules[0].draw() == rules[1].draw());
        ++wins[rules[0].points() == duel::PointsToWin ? 0 : 1];
    }
    std::printf("duel: %d and %d wins, %d too early, %d ties\n", wins[0], wins[1], early, ties);
    // The faster one wins more, wherever the lag is.
    CHECK(wins[0] > wins[1] && wins[1] > 20 && early > 50);

    // Nobody presses: nobody wins.
    duel::Rules idle;
    idle.start(4, 0);
    std::uint32_t now = 0;
    while (!idle.takeShot()) {
        idle.update(++now);
    }
    CHECK(idle.mine() == duel::NoPress);
    idle.receive({1, duel::NoPress});
    CHECK((idle.update(++now) & duel::Settled) != 0 && idle.winner() == 0 && idle.points() == 0);
}

void testSea()
{
    int shots = 0;
    for (std::uint32_t seed = 1; seed <= 3000; ++seed) {
        sea_battle::Rules rules[2];
        for (int side = 0; side < 2; ++side) {
            rules[side].deal(seed * 2U + static_cast<std::uint32_t>(side));
            int cells = 0;
            for (int cell = 0; cell < sea_battle::Cells; ++cell) {
                int here = 0;
                for (const auto& ship : rules[side].fleet()) {
                    here += sea_battle::covers(ship, cell) ? 1 : 0;
                }
                CHECK(here <= 1);
                cells += here;
            }
            CHECK(cells == 11);
        }
        rules[0].begin(seed % 2U == 0);
        rules[1].begin(seed % 2U != 0);
        for (int turn = 0; turn < 200 && !rules[0].over(); ++turn) {
            CHECK(rules[0].myTurn() != rules[1].myTurn());
            const int side = rules[0].myTurn() ? 0 : 1;
            CHECK(!rules[side].answer(0));
            int cell = 0;
            do {
                cell = static_cast<int>(generator() % sea_battle::Cells);
            } while (rules[side].theirs()[static_cast<std::size_t>(cell)] != sea_battle::Mark::Unknown);
            CHECK(rules[side].shoot(cell) && !rules[side].shoot(cell));
            const auto answer = rules[1 - side].answer(cell);
            CHECK(answer && rules[side].apply(*answer) && !rules[side].apply(*answer));
        }
        CHECK(rules[0].over() && rules[1].over() && rules[0].won() == rules[1].lost() &&
              rules[0].won() != rules[1].won());
        shots += rules[0].shots() + rules[1].shots();
        // What is drawn as empty is really empty.
        for (int side = 0; side < 2; ++side) {
            for (int cell = 0; cell < sea_battle::Cells; ++cell) {
                const auto mark = rules[side].theirs()[static_cast<std::size_t>(cell)];
                bool ship       = false;
                for (const auto& other : rules[1 - side].fleet()) {
                    ship = ship || sea_battle::covers(other, cell);
                }
                CHECK(mark == sea_battle::Mark::Unknown || (mark == sea_battle::Mark::Miss) != ship);
            }
        }
    }
    std::printf("sea: %d shots in a game, at random\n", shots / 3000);
    sea_battle::Rules rules;
    rules.deal(1);
    rules.begin(true);
    CHECK(rules.shoot(3) && !rules.apply({4, sea_battle::Mark::Hit, {}}));
    CHECK(!rules.apply({3, sea_battle::Mark::Sunk, {48, 4, false, 0}}) && !rules.shoot(-1));
}

struct Match {
    int first   = 0;
    int second  = 0;
    float rally = 0.0F;
    int seconds = 0;
};

// Hands that follow the ball, late and not exact.
Match playRing(std::uint32_t seed, int lag, float delay, float error)
{
    constexpr float Step = 1.0F / 60.0F;
    ring_pong::Rules rules[2];
    Mail<ring_pong::News> mail[2];
    rules[0].start(seed, true);
    rules[1].start(seed, false);
    float hand[2] = {}, wrong[2] = {};
    int balls = 0, hits = 0, step = 0;
    for (; step < 60 * 1200; ++step) {
        for (int side = 0; side < 2; ++side) {
            auto& mine = rules[side];
            ring_pong::News news;
            while (mail[side].take(step, news)) {
                const auto events = mine.receive(news);
                balls += (events & ring_pong::Won) != 0 ? 1 : 0;
                wrong[side] = error * (static_cast<float>(generator() % 2001U) / 1000.0F - 1.0F);
            }
            const float wanted = mine.phase() == ring_pong::Phase::Coming ? mine.landing() + wrong[side] : 0.0F;
            hand[side] += std::clamp((wanted - hand[side]) * Step / delay, -260.0F * Step, 260.0F * Step);
            const auto events = mine.step(hand[side], Step);
            hits += (events & ring_pong::Hit) != 0 ? 1 : 0;
            CHECK(std::hypot(mine.ball().x, mine.ball().y) < 500.0F && std::isfinite(mine.ball().x));
            if (const auto told = mine.takeNews()) {
                mail[1 - side].put(step, lag, *told);
            }
        }
        if (rules[0].phase() == ring_pong::Phase::Over && rules[1].phase() == ring_pong::Phase::Over) {
            break;
        }
    }
    CHECK(rules[0].phase() == ring_pong::Phase::Over && rules[1].phase() == ring_pong::Phase::Over);
    CHECK(rules[0].points() == rules[1].theirPoints() && rules[1].points() == rules[0].theirPoints());
    CHECK(rules[0].won() != rules[1].won());
    return {rules[0].points(), rules[1].points(), static_cast<float>(hits) / static_cast<float>(std::max(1, balls)),
            step / 60};
}

void testRing()
{
    for (const int lag : {0, 2, 12}) {
        for (const auto& [name, delay, error] : {std::tuple{"beginners", 0.22F, 30.0F},
                                                 std::tuple{"usual", 0.12F, 22.0F}, std::tuple{"good", 0.06F, 13.0F}}) {
            Match sum;
            int won = 0;
            for (std::uint32_t seed = 1; seed <= 60; ++seed) {
                const Match match = playRing(seed, lag, delay, error);
                sum.rally += match.rally / 60.0F;
                sum.seconds += match.seconds;
                won += match.first > match.second ? 1 : 0;
            }
            std::printf("ring, %d ms late, %s: %.1f hits for a point, %d s, first wins %d of 60\n", lag * 1000 / 60,
                        name, static_cast<double>(sum.rally), sum.seconds / 60, won);
            CHECK(sum.seconds / 60 > 20 && sum.seconds / 60 < 420);
            // Fair, also with a slow radio.
            CHECK(won > 15 && won < 45);
        }
    }
}

pet::Pet hatched()
{
    pet::Pet pet;
    while (!pet.warm(1000)) {
    }
    // Hungry and bored enough to want something.
    pet.live(1000 + 3 * 3600);
    return pet;
}

void testPet()
{
    pet_visit::Visit homes[2];
    homes[0].start(hatched());
    homes[1].start(pet::Pet{});
    const auto deliver = [&homes](int from) {
        std::uint8_t events = 0;
        while (const auto message = homes[from].takeMessage()) {
            events |= homes[1 - from].receive(*message);
        }
        return events;
    };
    CHECK(homes[1].send() == pet_visit::Result::StillAnEgg && homes[1].treat() == pet_visit::Result::StillAnEgg);
    CHECK(homes[0].send() == pet_visit::Result::Done && homes[0].away());
    CHECK(deliver(0) == pet_visit::GuestCame && homes[1].guest() && homes[1].guest()->food() == homes[0].own().food());
    CHECK(homes[0].treat() == pet_visit::Result::Nobody);
    // What happens there arrives at home.
    const int food = homes[0].own().food();
    CHECK(homes[1].treat() == pet_visit::Result::Done && deliver(1) == pet_visit::GotTreat);
    CHECK(homes[0].own().food() > food && homes[0].takeChanged() && !homes[0].takeChanged());
    CHECK(homes[1].ball() == pet_visit::Result::Done && deliver(1) == pet_visit::GotBall);
    CHECK(homes[0].own().fun() == homes[1].guest()->fun() && homes[0].own().food() == homes[1].guest()->food());
    // It never gets more than it wants.
    int treats = 0;
    while (homes[1].treat() == pet_visit::Result::Done && treats < 50) {
        ++treats;
    }
    CHECK(treats < 5);
    deliver(1);
    CHECK(homes[0].call() == pet_visit::Result::Done && deliver(0) == pet_visit::GuestLeft && !homes[1].guest());
    CHECK(!homes[0].away() && homes[0].own().stage() != pet::Stage::Egg);
    // At home nobody else feeds it.
    CHECK(homes[0].receive({static_cast<std::uint8_t>(pet_visit::Kind::Treat)}) == 0);

    // The link breaks while both are away.
    pet_visit::Visit pair[2];
    pair[0].start(hatched());
    pair[1].start(hatched());
    pair[0].send();
    pair[1].send();
    pair[1].receive(*pair[0].takeMessage());
    pair[0].alone();
    pair[1].alone();
    for (const auto& home : pair) {
        CHECK(!home.away() && !home.guest() && home.own().stage() != pet::Stage::Egg);
    }
    // Damaged messages.
    for (int count = 0; count < 50000; ++count) {
        pet_visit::Message message(generator() % 140U);
        for (auto& byte : message) {
            byte = static_cast<std::uint8_t>(generator());
        }
        if (!message.empty()) {
            message[0] = static_cast<std::uint8_t>(generator() % 7U);
        }
        pair[0].receive(message);
        CHECK(!pair[0].guest() && pair[0].own().stage() != pet::Stage::Egg);
    }
}

}  // namespace

int main()
{
    testDuel();
    testSea();
    testRing();
    testPet();
    return finish();
}
