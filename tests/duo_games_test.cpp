/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_defuse/defuse_rules.h>
#include <apps/app_duel/duel_rules.h>
#include <apps/app_liars_dice/liars_rules.h>
#include <apps/app_pet_visit/visit_rules.h>
#include <apps/app_ring_pong/ring_rules.h>
#include <apps/app_sea_battle/sea_rules.h>
#include <apps/app_spy_code/spy_rules.h>
#include <apps/app_sumo/sumo_rules.h>
#include <apps/app_tug_of_worlds/tug_rules.h>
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

// Pushes the other one out, from the side of the center, and does not fall. Clumsy: late and not exact.
sumo::Vector sumoHand(const sumo::Rules& rules, float wrong)
{
    const auto mine   = rules.mine();
    const auto their  = rules.their();
    const float edge  = std::hypot(mine.place.x, mine.place.y) / rules.table();
    float x           = their.place.x - mine.place.x + their.speed.x * 0.1F;
    float y           = their.place.y - mine.place.y + their.speed.y * 0.1F;
    const float going = (mine.speed.x * mine.place.x + mine.speed.y * mine.place.y) / 100.0F;
    if (edge + going * 0.004F > 0.75F) {
        x = -mine.place.x - mine.speed.x * 0.3F;
        y = -mine.place.y - mine.speed.y * 0.3F;
    }
    const float size  = std::max(1.0F, std::hypot(x, y));
    const float angle = std::atan2(y, x) + wrong;
    return {std::cos(angle) * std::min(1.0F, size / 20.0F), std::sin(angle) * std::min(1.0F, size / 20.0F)};
}

void testSumo()
{
    constexpr float Step = 1.0F / 60.0F;
    for (const int lag : {0, 2, 5}) {
        int won[2] = {}, bouts = 0, steps = 0, dashes = 0;
        double apart = 0.0;
        int looked   = 0;
        int trip     = 0;
        for (std::uint32_t seed = 1; seed <= 200; ++seed) {
            sumo::Rules rules[2];
            Mail<sumo::Bytes> news[2], states[2];
            rules[0].start(true);
            rules[1].start(false);
            float wrong[2] = {};
            int step       = 0;
            for (; step < 60 * 900; ++step) {
                for (int side = 0; side < 2; ++side) {
                    auto& mine = rules[side];
                    sumo::Bytes bytes;
                    while (news[side].take(step, bytes)) {
                        mine.receive(bytes);
                    }
                    while (states[side].take(step, bytes)) {
                        // A tenth is lost.
                        if (generator() % 10U != 0) {
                            mine.receiveState(bytes);
                        }
                    }
                    if (step % 12 == 0) {
                        wrong[side] = static_cast<float>(generator() % 2001U) / 1000.0F - 1.0F;
                    }
                    const bool dash   = generator() % 150U == 0;
                    const auto events = mine.step(sumoHand(mine, wrong[side]), dash, Step);
                    dashes += (events & sumo::Dashed) != 0 ? 1 : 0;
                    bouts += side == 0 && (events & (sumo::Fell | sumo::Won)) != 0 ? 1 : 0;
                    CHECK(std::isfinite(mine.mine().place.x) &&
                          std::hypot(mine.mine().place.x, mine.mine().place.y) < 900.0F);
                    if (const auto told = mine.takeNews()) {
                        news[1 - side].put(step, lag, *told);
                    }
                    if (step % 2 == 0) {
                        states[1 - side].put(step, lag, mine.state());
                    }
                }
                if (rules[0].phase() == sumo::Phase::Fighting && rules[1].phase() == sumo::Phase::Fighting) {
                    apart += std::hypot(rules[0].mine().place.x + rules[1].their().place.x,
                                        rules[0].mine().place.y + rules[1].their().place.y);
                    ++looked;
                }
                if (rules[0].phase() == sumo::Phase::Over && rules[1].phase() == sumo::Phase::Over) {
                    break;
                }
            }
            steps += step;
            trip = rules[0].roundTrip();
            CHECK(rules[0].phase() == sumo::Phase::Over && rules[1].phase() == sumo::Phase::Over);
            CHECK(rules[0].points() == rules[1].theirPoints() && rules[1].points() == rules[0].theirPoints());
            CHECK(rules[0].won() != rules[1].won());
            ++won[rules[0].won() ? 0 : 1];
        }
        std::printf("sumo, lag %d: %d and %d wins, %.1f s for a bout, %.1f px apart, %d dashes, %d ms\n", lag, won[0],
                    won[1], steps / 60.0 / bouts, apart / looked, dashes, trip);
        // The host has no real advantage, and the two pictures agree.
        CHECK(won[0] > 60 && won[1] > 60 && apart / looked < 8.0);
        CHECK(steps / 60.0 / bouts > 4.0 && steps / 60.0 / bouts < 45.0);
    }
    // Two that never move: the table shrinks under them.
    sumo::Rules idle;
    idle.start(true);
    int step = 0;
    while (idle.phase() != sumo::Phase::Over && step < 60 * 600) {
        idle.step({}, false, 1.0F / 60.0F);
        ++step;
    }
    CHECK(idle.phase() == sumo::Phase::Over);
    // Nonsense from the radio.
    sumo::Rules guest;
    guest.start(false);
    for (int count = 0; count < 20000; ++count) {
        sumo::Bytes bytes(generator() % 24U);
        std::generate(bytes.begin(), bytes.end(), []() { return static_cast<std::uint8_t>(generator() % 4U); });
        guest.receive(bytes);
        guest.receiveState(bytes);
        guest.step({}, false, 1.0F / 60.0F);
    }
    CHECK(std::isfinite(guest.mine().place.x));
}

void testDefuse()
{
    int rules_used[4] = {}, wires_cut[defuse::WireCount] = {}, kinds[defuse::KindCount] = {};
    for (std::uint32_t seed = 1; seed <= 4000; ++seed) {
        const int level = static_cast<int>(seed % 5U);
        defuse::Bomb bomb, book;
        bomb.start(seed * 2654435761U | 1U, level);
        book.start(seed * 2654435761U | 1U, level);
        CHECK(bomb.stages() == std::min(6, 3 + level) && !bomb.over());
        const auto& manual = book.manual();
        int guard          = 0;
        while (!bomb.over() && ++guard < 100) {
            const auto stage = bomb.stage();
            const int number = bomb.stageNumber();
            ++kinds[static_cast<int>(stage.kind)];
            switch (stage.kind) {
                case defuse::Kind::Wires: {
                    // Read again here as a player would, from the words.
                    int used = 0;
                    for (; used < 3; ++used) {
                        const auto& rule   = manual.wires[static_cast<std::size_t>(used)];
                        const auto text    = rule.condition();
                        const auto count   = std::count(stage.wires.begin(), stage.wires.end(), rule.color);
                        const bool applies = (text.rfind("No ", 0) == 0 && count == 0) ||
                                             (text.rfind("Two", 0) == 0 && count >= 2) ||
                                             (text.rfind("The first", 0) == 0 && stage.wires[0] == rule.color) ||
                                             (text.rfind("The last", 0) == 0 && stage.wires[4] == rule.color) ||
                                             (text.rfind("First and", 0) == 0 && stage.wires[0] == stage.wires[4]);
                        if (applies) {
                            break;
                        }
                    }
                    ++rules_used[used];
                    const int wire = defuse::wireToCut(manual, stage.wires);
                    CHECK(wire >= 0 && wire < defuse::WireCount);
                    const auto& rule = manual.wires[static_cast<std::size_t>(used)];
                    if (rule.cut == defuse::WireRule::Cut::FirstOf) {
                        CHECK(stage.wires[static_cast<std::size_t>(wire)] == rule.color);
                    } else {
                        CHECK(wire == static_cast<int>(rule.cut));
                    }
                    ++wires_cut[wire];
                    CHECK((bomb.cutWire(wire) & defuse::Solved) != 0);
                    break;
                }
                case defuse::Kind::Symbols: {
                    const int row = defuse::rowOf(manual, stage.keys);
                    CHECK(row >= 0);
                    for (const auto symbol : manual.rows[static_cast<std::size_t>(row)]) {
                        const auto place = std::find(stage.keys.begin(), stage.keys.end(), symbol) - stage.keys.begin();
                        if (place < defuse::KeyCount) {
                            CHECK((bomb.pressKey(static_cast<int>(place)) & (defuse::Right | defuse::Solved)) != 0);
                        }
                    }
                    break;
                }
                case defuse::Kind::Lights:
                    for (const auto color : stage.flashes) {
                        CHECK((bomb.pressButton(manual.lights[static_cast<std::size_t>(color)]) &
                               (defuse::Right | defuse::Solved)) != 0);
                    }
                    break;
                case defuse::Kind::Dial:
                    CHECK((bomb.setDial(manual.dial[static_cast<std::size_t>(stage.letter)]
                                                   [static_cast<std::size_t>(stage.lamps - 1)]) &
                           defuse::Solved) != 0);
                    break;
            }
            CHECK(bomb.stageNumber() == number + 1);
        }
        CHECK(bomb.defused() && bomb.mistakes() == 0);
    }
    std::printf("defuse: rules %d %d %d %d, wires %d %d %d %d %d, kinds %d %d %d %d\n", rules_used[0], rules_used[1],
                rules_used[2], rules_used[3], wires_cut[0], wires_cut[1], wires_cut[2], wires_cut[3], wires_cut[4],
                kinds[0], kinds[1], kinds[2], kinds[3]);
    CHECK(*std::min_element(rules_used, rules_used + 4) > 200 && *std::min_element(wires_cut, wires_cut + 5) > 200);

    // Three mistakes, ten seconds each, and it explodes. Without hands too.
    for (std::uint32_t seed = 1; seed < 300; ++seed) {
        defuse::Bomb bomb;
        bomb.start(seed, 0);
        const float before = bomb.secondsLeft();
        for (int count = 0; count < 500 && !bomb.over(); ++count) {
            const int stage = bomb.stageNumber();
            const auto told = static_cast<std::uint8_t>(bomb.cutWire(count % 5) | bomb.pressKey(count % 4) |
                                                        bomb.pressButton(static_cast<defuse::Button>(count % 3)) |
                                                        bomb.setDial(count % 10));
            CHECK((told & defuse::Solved) == 0 || bomb.stageNumber() > stage);
        }
        CHECK(bomb.over());
        CHECK(std::abs(before - bomb.secondsLeft() - 10.0F * static_cast<float>(bomb.mistakes())) < 0.01F);
        CHECK(bomb.defused() == (bomb.mistakes() < defuse::Mistakes));
        defuse::Bomb slow;
        slow.start(seed, 1);
        int seconds = 0;
        for (int step = 0; step < 60 * 400 && !slow.over(); ++step) {
            seconds += (slow.step(1.0F / 60.0F) & defuse::Tick) != 0 ? 1 : 0;
        }
        CHECK(slow.over() && !slow.defused() && std::abs(seconds - 170) <= 1);
    }
}

// Tries only what the answers still allow.
spy_code::Code spyGuess(const spy_code::Side& side)
{
    using namespace spy_code;
    const std::uint32_t from = generator() % 1296U;
    for (std::uint32_t step = 0; step < 1296U; ++step) {
        std::uint32_t rest = (from + step) % 1296U;
        Code code{};
        for (auto& number : code) {
            number = static_cast<std::uint8_t>(1U + rest % 6U);
            rest /= 6U;
        }
        bool possible = true;
        for (std::size_t index = 0; index < side.count && possible; ++index) {
            const Answer answer = compare(code, side.tries[index].code);
            possible            = answer.right == side.tries[index].answer.right &&
                       answer.elsewhere == side.tries[index].answer.elsewhere;
        }
        if (possible) {
            return code;
        }
    }
    CHECK(false);
    return {1, 1, 1, 1};
}

void testSpy()
{
    using namespace spy_code;
    CHECK(compare({1, 2, 3, 4}, {1, 2, 3, 4}).open());
    CHECK(compare({1, 1, 2, 2}, {2, 2, 1, 1}).right == 0 && compare({1, 1, 2, 2}, {2, 2, 1, 1}).elsewhere == 4);
    CHECK(compare({1, 1, 2, 3}, {1, 4, 1, 1}).right == 1 && compare({1, 1, 2, 3}, {1, 4, 1, 1}).elsewhere == 1);
    CHECK(compare({5, 5, 5, 5}, {1, 2, 3, 4}).right == 0 && compare({5, 5, 5, 5}, {1, 2, 3, 4}).elsewhere == 0);

    int won[2] = {}, draws = 0, closed = 0, tries = 0, opened = 0, late = 0;
    for (int game = 0; game < 2000; ++game) {
        Rules rules[2];
        Mail<Bytes> mail[2];
        rules[0].start();
        rules[1].start();
        // The second one thinks for longer. Sometimes somebody does not play at all.
        const bool lazy = game % 50 == 0;
        int now         = 0;
        for (; now < 60000; ++now) {
            for (int side = 0; side < 2; ++side) {
                auto& mine = rules[side];
                Bytes bytes;
                while (mail[side].take(now, bytes)) {
                    mine.receive(bytes);
                    // Something that comes twice changes nothing.
                    const auto count = mine.their().count;
                    mine.receive(bytes);
                    CHECK(mine.their().count == count);
                }
                const auto before = mine.phase();
                mine.step({1, 2, 3, 4}, 0.1F);
                late += lazy && mine.phase() != before ? 1 : 0;
                if (!(lazy && side == 1) && generator() % (side == 0 ? 60U : 70U) == 0) {
                    if (mine.phase() == Phase::Hiding) {
                        CHECK((mine.enter({0, 1, 2, 3}) | mine.enter({1, 2, 3, 7})) == 0);
                        CHECK((mine.enter(spyGuess({})) & Hidden) != 0);
                    } else if (mine.phase() == Phase::Trying) {
                        CHECK((mine.enter(spyGuess(mine.mine())) & Tried) != 0);
                    }
                }
                while (auto told = mine.takeNews()) {
                    mail[1 - side].put(now, 1 + static_cast<int>(generator() % 30U), *told);
                }
            }
            if (rules[0].phase() == Phase::Shown && rules[1].phase() == Phase::Shown) {
                break;
            }
        }
        CHECK(rules[0].phase() == Phase::Shown && rules[1].phase() == Phase::Shown);
        CHECK(rules[0].secret() == rules[1].theirSecret() && rules[1].secret() == rules[0].theirSecret());
        const End ends[2] = {rules[0].end(), rules[1].end()};
        CHECK((ends[0] == End::Won) == (ends[1] == End::Lost) && (ends[0] == End::Lost) == (ends[1] == End::Won));
        if (ends[0] == End::Draw) {
            ++draws;
            closed += rules[0].mine().opened() ? 0 : 1;
        } else if (!lazy) {
            ++won[ends[0] == End::Won ? 0 : 1];
        }
        for (const auto& mine : rules) {
            if (mine.mine().opened() && !lazy) {
                tries += static_cast<int>(mine.mine().count);
                ++opened;
            }
        }
        rules[0].finish();
        CHECK(rules[0].phase() == Phase::Over && rules[0].end() == ends[0]);
    }
    CHECK(late > 0);
    std::printf("spy code: %d and %d wins, %d draws (%d closed), %.2f tries to open\n", won[0], won[1], draws, closed,
                double(tries) / opened);
    CHECK(won[0] > 850 && won[1] > 800 && draws < 40);
}

// What one thinks: how many dice of a face there are, with its own and a third of the others. Sometimes it lies.
void liarsTurn(liars_dice::Rules& rules, int brave, int& lies)
{
    using namespace liars_dice;
    const auto guess = [&rules](int face) {
        int mine = 0;
        for (int index = 0; index < rules.myDice(); ++index) {
            const int die = rules.mine()[static_cast<std::size_t>(index)];
            mine += die == face || die == 1 ? 1 : 0;
        }
        return static_cast<double>(mine) + rules.theirDice() / 3.0;
    };
    if (rules.canCall() && (!rules.least() || rules.last().count > guess(rules.last().face) + 1.0 + brave * 0.1)) {
        CHECK(rules.call() == ICall);
        return;
    }
    Bid best     = *rules.least();
    double value = -99.0;
    for (int face = FirstFace; face <= LastFace; ++face) {
        if (const auto bid = rules.leastOf(face)) {
            const double good = guess(face) - bid->count + static_cast<double>(generator() % 100U) / 60.0;
            if (good > value) {
                value = good;
                best  = *bid;
            }
        }
    }
    lies += rules.countOf(best.face) < best.count ? 1 : 0;
    CHECK(rules.bid(best) == IBid);
}

void testLiars()
{
    using namespace liars_dice;
    int won[2] = {}, hands = 0, bids = 0, lies = 0, caught = 0, calls = 0, faces[7] = {};
    for (std::uint32_t seed = 1; seed <= 3000; ++seed) {
        Rules rules[2];
        Mail<Bytes> mail[2];
        const bool host_first = seed % 2U == 0;
        rules[0].start(seed * 2654435761U | 1U, true, host_first);
        rules[1].start(seed * 2654435761U | 1U, false, !host_first);
        int shown[2] = {};
        int now      = 0;
        for (; now < 20000; ++now) {
            for (int side = 0; side < 2; ++side) {
                auto& mine = rules[side];
                Bytes bytes;
                while (mail[side].take(now, bytes)) {
                    mine.receive(bytes);
                }
                if (mine.myTurn() && generator() % 5U == 0) {
                    const int before = lies;
                    liarsTurn(mine, static_cast<int>(generator() % 10U), lies);
                    bids += mine.phase() == Phase::Bidding ? 1 : 0;
                    if (mine.phase() == Phase::Shown) {
                        ++calls;
                        caught += mine.handWon() ? 1 : 0;
                        CHECK(before == lies);
                    }
                } else if (mine.phase() == Phase::Shown && ++shown[side] > 10 + static_cast<int>(generator() % 20U)) {
                    shown[side] = 0;
                    mine.next();
                    if (side == 0 && mine.phase() == Phase::Bidding) {
                        ++hands;
                        for (int index = 0; index < mine.myDice(); ++index) {
                            ++faces[mine.mine()[static_cast<std::size_t>(index)]];
                        }
                    }
                }
                if (auto told = mine.takeNews()) {
                    mail[1 - side].put(now, 1 + static_cast<int>(generator() % 4U), *told);
                }
            }
            if (rules[0].hand() == rules[1].hand()) {
                CHECK(rules[0].mine() == rules[1].their() && rules[1].mine() == rules[0].their());
            }
            if (rules[0].phase() == Phase::Over && rules[1].phase() == Phase::Over) {
                break;
            }
        }
        CHECK(rules[0].phase() == Phase::Over && rules[1].phase() == Phase::Over);
        CHECK(rules[0].points() == rules[1].theirPoints() && rules[1].points() == rules[0].theirPoints());
        CHECK(rules[0].won() != rules[1].won());
        ++won[rules[0].won() ? 0 : 1];
    }
    std::printf("liar's dice: %d and %d wins, %.1f bids for a hand, %d%% false, %d%% of the calls right\n", won[0],
                won[1], double(bids) / (hands + 3000), lies * 100 / bids, caught * 100 / calls);
    CHECK(won[0] > 1350 && won[1] > 1350);
    int all = 0;
    for (const int face : faces) {
        all += face;
    }
    for (int face = 1; face <= 6; ++face) {
        CHECK_NEAR(faces[face] / double(all), 1.0 / 6.0, 0.01);
    }

    Rules rules;
    rules.start(5, true, true);
    CHECK(!rules.canCall() && rules.call() == 0);
    CHECK((*rules.least() == Bid{1, 2}) && !rules.allowed({1, 1}) && !rules.allowed({11, 3}) && !rules.allowed({1, 7}));
    CHECK(rules.bid({3, 4}) == IBid && rules.bid({4, 4}) == 0);
    CHECK(rules.receive({1, 1, 3, 4}) == 0 && rules.receive({1, 2, 4, 4}) == 0);
    CHECK(rules.receive({1, 1, 3, 5}) == TheyBid && rules.canCall());
    CHECK((*rules.least() == Bid{3, 6}) && (*rules.leastOf(5) == Bid{4, 5}) && (*rules.leastOf(2) == Bid{4, 2}));
    CHECK(rules.bid({10, 6}) == IBid);
    CHECK(rules.receive({2, 1}) == TheyCall && rules.phase() == Phase::Shown);
    // Nonsense from the radio.
    for (int count = 0; count < 20000; ++count) {
        Bytes bytes(generator() % 6U);
        std::generate(bytes.begin(), bytes.end(), []() { return static_cast<std::uint8_t>(generator() % 7U); });
        rules.receive(bytes);
        CHECK(rules.dice() >= 5 && rules.dice() <= 10);
        if (rules.myTurn() && rules.least()) {
            rules.bid(*rules.least());
        } else if (rules.phase() == Phase::Over) {
            rules.start(static_cast<std::uint32_t>(count), false, false);
        }
    }
}

// Goes for what is small and near, or for the other one, and away from what is large.
tug_of_worlds::Vector tugHand(const tug_of_worlds::Rules& rules, float wrong, bool& dash)
{
    using namespace tug_of_worlds;
    const Vector at = rules.mine().place;
    Vector goal     = {0.0F, 0.0F};
    Vector away;
    float best = 0.0F;
    for (const auto& body : rules.bodies()) {
        if (rules.grown(body) < 1.0F) {
            continue;
        }
        const Vector place = rules.placeOf(body);
        const float far    = std::max(1.0F, std::hypot(place.x - at.x, place.y - at.y) - rules.mine().radius);
        if (rules.edible(body)) {
            const float value = body.radius * body.radius / (far + 20.0F);
            if (far < 160.0F && value > best) {
                best = value;
                goal = place;
            }
        } else if (far < body.radius + 22.0F) {
            away.x += (at.x - place.x) / far;
            away.y += (at.y - place.y) / far;
        }
    }
    const Vector other = rules.their().place;
    const float far    = std::max(1.0F, std::hypot(other.x - at.x, other.y - at.y));
    dash               = false;
    if (rules.canEatThem() && far < 190.0F) {
        goal = other;
        dash = far < rules.mine().radius * 2.2F && generator() % 30U == 0;
    } else if (rules.theyCanEat() && far < rules.their().radius + 75.0F) {
        away.x += (at.x - other.x) / far * 1.6F;
        away.y += (at.y - other.y) / far * 1.6F;
        dash = far < rules.their().radius + 25.0F && generator() % 30U == 0;
    }
    const float size = std::max(1.0F, std::hypot(goal.x - at.x, goal.y - at.y));
    return {std::clamp((goal.x - at.x) / size + away.x + wrong * 0.4F, -1.0F, 1.0F),
            std::clamp((goal.y - at.y) / size + away.y - wrong * 0.4F, -1.0F, 1.0F)};
}

void testTug()
{
    using namespace tug_of_worlds;
    constexpr float Step = 1.0F / 60.0F;
    for (const int lag : {0, 2, 6}) {
        int won[2] = {}, bouts = 0, eaten = 0, different = 0;
        long steps = 0, eats = 0, hits = 0;
        double radius = 0.0, winner = 0.0;
        for (std::uint32_t seed = 1; seed <= 100; ++seed) {
            Rules rules[2];
            Mail<Bytes> news[2], states[2];
            rules[0].start(seed * 7919U, true);
            rules[1].start(seed * 7919U, false);
            float wrong[2] = {};
            int step       = 0;
            for (; step < 60 * 400; ++step) {
                for (int side = 0; side < 2; ++side) {
                    auto& mine = rules[side];
                    Bytes bytes;
                    std::uint16_t events = 0;
                    while (news[side].take(step, bytes)) {
                        events |= mine.receive(bytes);
                    }
                    while (states[side].take(step, bytes)) {
                        if (generator() % 10U != 0) {
                            mine.receiveState(bytes);
                        }
                    }
                    if (step % 20 == 0) {
                        wrong[side] = static_cast<float>(generator() % 2001U) / 1000.0F - 1.0F;
                    }
                    bool dash       = false;
                    const auto hand = tugHand(mine, wrong[side], dash);
                    events |= mine.step(hand, dash, Step);
                    eats += (events & Ate) != 0 ? 1 : 0;
                    hits += (events & Hit) != 0 ? 1 : 0;
                    if (side == 0 && (events & (Won | Lost)) != 0) {
                        ++bouts;
                        eaten += mine.eaten() ? 1 : 0;
                        radius += std::min(mine.mine().radius, mine.their().radius);
                        winner += std::max(mine.mine().radius, mine.their().radius);
                    }
                    CHECK(std::hypot(mine.mine().place.x, mine.mine().place.y) <= SpaceRadius);
                    while (auto told = mine.takeNews()) {
                        news[1 - side].put(step, lag, *told);
                    }
                    if (auto state = mine.state(); step % 2 == 0 && !state.empty()) {
                        states[1 - side].put(step, lag, state);
                    }
                }
                if (rules[0].phase() == Phase::Over && rules[1].phase() == Phase::Over) {
                    break;
                }
                if (step % 60 == 0 && news[0].items.empty() && news[1].items.empty() &&
                    rules[0].phase() == Phase::Playing && rules[1].phase() == Phase::Playing) {
                    for (std::size_t index = 0; index < Rules::BodyCount; ++index) {
                        const auto& one   = rules[0].bodies()[index];
                        const auto& other = rules[1].bodies()[index];
                        different += one.serial != other.serial || one.radius != other.radius ? 1 : 0;
                    }
                }
            }
            steps += step;
            CHECK(rules[0].phase() == Phase::Over && rules[1].phase() == Phase::Over);
            CHECK(rules[0].points() == rules[1].theirPoints() && rules[1].points() == rules[0].theirPoints());
            CHECK(rules[0].won() != rules[1].won());
            ++won[rules[0].won() ? 0 : 1];
        }
        CHECK(different == 0);
        std::printf(
            "worlds, lag %d: %d and %d wins, %.0f s for a bout, %d%% eaten, radius %.0f and %.0f, %.0f eats and "
            "%.1f hits for each\n",
            lag, won[0], won[1], steps / 60.0 / bouts, eaten * 100 / bouts, winner / bouts, radius / bouts,
            eats / 2.0 / bouts, hits / 2.0 / bouts);
        CHECK(won[0] > 30 && won[1] > 30);
    }
    // Nonsense from the radio.
    for (const bool host : {true, false}) {
        Rules rules;
        rules.start(3, host);
        for (int count = 0; count < 20000; ++count) {
            Bytes bytes(generator() % 15U);
            std::generate(bytes.begin(), bytes.end(), []() { return static_cast<std::uint8_t>(generator() % 256U); });
            if (bytes.size() > 1 && generator() % 2U == 0) {
                bytes[0] = static_cast<std::uint8_t>(1U + generator() % 2U);
                bytes[1] = 1;
            }
            rules.receive(bytes);
            rules.receiveState(bytes);
            rules.step({0.5F, 0.1F}, count % 50 == 0, Step);
            while (rules.takeNews()) {
            }
            CHECK(std::isfinite(rules.mine().place.x) && std::isfinite(rules.their().place.x));
            if (rules.phase() == Phase::Over) {
                rules.start(static_cast<std::uint32_t>(count), host);
            }
        }
    }
}

}  // namespace

int main()
{
    testDuel();
    testLiars();
    testSpy();
    testTug();
    testSea();
    testRing();
    testPet();
    testSumo();
    testDefuse();
    return finish();
}
