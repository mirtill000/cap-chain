/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_pet/pet.h>
#include <apps/app_pet/pet_body.h>
#include <apps/app_pet/pet_games.h>
#include <apps/app_pet/pet_home.h>
#include <apps/common/calendar/calendar.h>
#include <cmath>
#include <random>

using pet::Body;
using pet::Mood;
using pet::Pet;
using pet::Reply;
using pet::Stage;

namespace {

constexpr std::int64_t Hour = 3600;
constexpr std::int64_t Day  = 24 * Hour;
constexpr std::int64_t Born = 20000 * Day;

Pet hatched()
{
    Pet pet;
    for (int press = 1; press <= pet::HatchWarmth; ++press) {
        CHECK(pet.stage() == Stage::Egg);
        CHECK(pet.warm(Born) == (press == pet::HatchWarmth));
    }
    return pet;
}

void checkRange(const Pet& pet)
{
    for (const int value : {pet.food(), pet.fun(), pet.rest()}) {
        CHECK(value >= 0 && value <= 100);
    }
    CHECK(pet.day() >= 1 && pet.day() <= 9999);
}

void testCalendar()
{
    CHECK(common::daysSinceEpoch(1970, 1, 1) == 0);
    CHECK(common::daysSinceEpoch(2000, 3, 1) == 11017);
    CHECK(common::daysSinceEpoch(2026, 12, 26) == 20813);
    CHECK(common::daysSinceEpoch(2028, 3, 1) - common::daysSinceEpoch(2028, 2, 28) == 2);
    CHECK(common::daysSinceEpoch(2027, 1, 1) - common::daysSinceEpoch(2026, 12, 31) == 1);
}

void testTime()
{
    Pet pet = hatched();
    CHECK(pet.stage() == Stage::Baby && pet.day() == 1 && pet.mood() == Mood::Happy);
    pet.live(Born + 5 * Hour);
    CHECK(pet.food() == 50 && pet.fun() == 40 && pet.rest() == 60);

    // Many short steps are the same as a long one, also with seconds left over.
    Pet steps = hatched();
    for (std::int64_t now = Born; now <= Born + 5 * Hour; now += 7) {
        steps.live(now);
    }
    steps.live(Born + 5 * Hour);
    CHECK(steps.food() == pet.food() && steps.fun() == pet.fun() && steps.rest() == pet.rest());

    pet.live(Born + 2 * Day);
    CHECK(pet.day() == 3 && pet.stage() == Stage::Young);
    pet.live(Born + 7 * Day);
    CHECK(pet.stage() == Stage::Adult);
    CHECK(pet.food() == 0);
    checkRange(pet);
}

void testClock()
{
    Pet pet = hatched();
    pet.live(Born + 3 * Day);
    const int day  = pet.day();
    const int food = pet.food();
    pet.live(0);
    CHECK(pet.day() == day && pet.food() == food);
    pet.live(Day);
    CHECK(pet.day() == day + 1);
    pet.live(Born * 50);
    checkRange(pet);
    CHECK(pet.day() == 9999);
}

void testCare()
{
    Pet pet = hatched();
    pet.live(Born + 14 * Hour);
    CHECK(pet.mood() == Mood::Bored || pet.mood() == Mood::Tired || pet.mood() == Mood::Hungry);
    CHECK(pet.feed() == Reply::Done);
    while (pet.feed() == Reply::Done) {
    }
    CHECK(pet.food() == 100 && pet.feed() == Reply::Enough);
    CHECK(pet.play() == Reply::TooTired);
    pet.sleep();
    CHECK(pet.mood() == Mood::Asleep && pet.feed() == Reply::Asleep && pet.play() == Reply::Asleep);
    pet.live(Born + 23 * Hour);
    CHECK(!pet.asleep() && pet.rest() > 90);
    int games = 0;
    while (pet.play() == Reply::Done) {
        ++games;
    }
    CHECK(games > 0 && pet.fun() >= 95);

    // It falls asleep alone, and can be woken up.
    Pet alone = hatched();
    alone.live(Born + 15 * Hour + 60);
    CHECK(alone.asleep());
    alone.wake();
    CHECK(!alone.asleep());
    alone.live(Born + 15 * Hour + 180);
    CHECK(!alone.asleep());
}

void testSave()
{
    Pet pet = hatched();
    pet.live(Born + 30 * Hour);
    pet.feed();
    Pet copy;
    copy.load(pet.save());
    CHECK(copy.save() == pet.save() && copy.day() == pet.day() && copy.food() == pet.food());
    for (const char* text : {"", "1", "2 0 0 1 1 1 5 0", "1 0 0 nan 1 1 5 0", "1 0 0 101 1 1 5 0", "1 9 0 1 1 1 5 0",
                             "1 0 0 1 1 1 9 0", "hello"}) {
        copy.load(text);
        CHECK(copy.stage() == Stage::Egg && copy.warmth() == 0);
    }
}

constexpr float Step = 0.033F;

void run(Body& body, float seconds, const pet::Hand& hand, bool walks = true)
{
    for (float passed = 0.0F; passed < seconds; passed += Step) {
        body.step(Step, hand, walks);
        CHECK(std::abs(body.x()) <= Body::Reach && std::abs(body.lean()) <= 1.0F);
        CHECK(std::abs(body.ball().x) <= Body::BallReach && body.ball().y >= 0.0F && body.ball().y < 130.0F);
    }
}

void testSlide()
{
    Body body;
    // Its feet hold on a small slope, but it leans.
    run(body, 2.0F, {0.25F, 0.0F, 1.0F});
    CHECK(body.x() == 0.0F && body.lean() > 0.2F);
    run(body, 2.5F, {0.9F, 0.0F, 1.0F});
    CHECK(body.x() > Body::Reach - 6.0F);
    run(body, 2.5F, {-0.9F, 0.0F, 1.0F});
    CHECK(body.x() < -Body::Reach + 6.0F);
    // Then it walks home.
    run(body, 6.0F, {});
    CHECK(std::abs(body.x()) < 3.0F);
    // Asleep it stays where it is.
    run(body, 2.0F, {0.9F, 0.0F, 1.0F}, false);
    CHECK(std::abs(body.x()) < 3.0F);
}

void testGame()
{
    // It also has fun when nobody tilts, or without a sensor.
    Body alone;
    alone.startGame();
    run(alone, Body::GameLength + 0.1F, {});
    CHECK(!alone.playing() && alone.catches() >= 2 && alone.takeCatch() && !alone.takeCatch());

    // Rolling the ball back to it helps.
    Body helped;
    helped.startGame();
    while (helped.playing()) {
        const float way = helped.x() - helped.ball().x;
        helped.step(Step, {std::clamp(way * 0.02F, -1.0F, 1.0F), 0.0F, 1.0F}, true);
    }
    std::printf("catches: %d alone, %d helped\n", alone.catches(), helped.catches());
    CHECK(helped.catches() > alone.catches());

    Pet pet = hatched();
    pet.live(Born + 10 * Hour);
    const int fun = pet.fun();
    pet.enjoy(3);
    CHECK(pet.fun() == fun + 6);
    pet.enjoy(-5);
    CHECK(pet.fun() == fun + 6);
    pet.enjoy(1000000);
    CHECK(pet.fun() == fun + 26);
}

void testDizzy()
{
    for (const pet::Hand& hand : {pet::Hand{0.0F, 0.0F, 2.4F}, pet::Hand{0.0F, -400.0F, 1.0F}}) {
        Body body;
        run(body, 0.2F, hand);
        CHECK(!body.dizzy());
        run(body, 0.5F, hand);
        CHECK(body.dizzy() && body.takeDizzy() && !body.takeDizzy());
        run(body, 3.5F, {});
        CHECK(!body.dizzy());
    }
    // Neither a tilt nor a slow turn is too much.
    Body calm;
    run(calm, 5.0F, {0.8F, 120.0F, 1.3F});
    CHECK(!calm.dizzy());
}

void testCradle()
{
    // Once each second, from side to side.
    Body body;
    int swings = 0;
    for (int half = 0; half < 6; ++half) {
        run(body, 1.0F, {half % 2 == 0 ? 0.6F : -0.6F, 0.0F, 1.0F});
        swings += body.takeSwing() ? 1 : 0;
    }
    CHECK(swings == 5 && body.swings() == 5);
    run(body, 3.0F, {});
    CHECK(body.swings() == 0);
    // Too fast is no cradle, and one side only neither.
    for (int half = 0; half < 20; ++half) {
        run(body, 0.15F, {half % 2 == 0 ? 0.6F : -0.6F, 0.0F, 1.0F});
        CHECK(!body.takeSwing());
    }
    run(body, 3.0F, {});
    for (int half = 0; half < 8; ++half) {
        run(body, 0.7F, {half % 2 == 0 ? 0.6F : 0.0F, 0.0F, 1.0F});
        CHECK(!body.takeSwing());
    }
}

void testAnyHand()
{
    std::mt19937 random(5);
    std::uniform_real_distribution<float> part(-1.0F, 1.0F);
    Body body;
    for (int round = 0; round < 3000; ++round) {
        if (round % 40 == 0) {
            body.startGame();
        }
        run(body, 0.2F, {part(random) * 3.0F, part(random) * 2000.0F, part(random) * 8.0F}, round % 7 != 0);
    }
}

}  // namespace

namespace {

void testHome()
{
    using pet::Home;
    using pet::Thing;
    Home home;
    home.walk(499, 100);
    CHECK(home.stars() == 0 && home.stepsToday() == 499);
    home.walk(1, 100);
    CHECK(home.stars() == 1 && home.takeGrowth() == 0);
    home.walk(3500, 100);
    CHECK(home.stars() == 8 && home.takeGrowth() == 1 && home.takeGrowth() == 0);
    // At most two days in a day.
    home.walk(20000, 100);
    CHECK(home.takeGrowth() == 1 && home.stars() == 48);
    // Without a clock it is still the same day.
    home.walk(100, -1);
    CHECK(home.stepsToday() == 24100);
    home.walk(0, 101);
    CHECK(home.stepsToday() == 0);

    CHECK(home.win(7, 101) == 7 && home.win(7, 101) == 3 && home.win(7, 101) == 0 && home.win(-5, 101) == 0);
    CHECK(home.win(4, 102) == 4 && home.stars() == 62);

    CHECK(!home.buy(Thing::Crown) && home.stars() == 62);
    CHECK(home.buy(Thing::Bow) && !home.buy(Thing::Bow) && has(home.used(), Thing::Bow));
    CHECK(home.buy(Thing::Flower) && has(home.used(), Thing::Flower) && !has(home.used(), Thing::Bow));
    CHECK(home.buy(Thing::Rug) && has(home.used(), Thing::Flower) && home.stars() == 32);
    home.use(Thing::Bow, true);
    CHECK(has(home.used(), Thing::Bow) && !has(home.used(), Thing::Flower) && has(home.owned(), Thing::Flower));
    home.use(Thing::Bow, false);
    home.use(Thing::Crown, true);
    CHECK(!has(home.used(), Thing::Bow) && !has(home.used(), Thing::Crown));

    home.walk(4100, 102);
    Home read;
    read.load(home.save());
    CHECK(read.save() == home.save() && read.takeGrowth() == 1);
    for (const char* text : {"", "1", "2 5 0 0 1 0 0 0 0 0", "1 -5 0 0 1 0 0 0 0 0", "1 5 1 2 1 0 0 0 0 0",
                             "1 5 999999 0 1 0 0 0 0 0", "1 5 0 0 1 0 0 0 0 500", "1 5 0 0 1 0 99 0 0 0"}) {
        read.load(text);
        CHECK(read.stars() == 0 && read.owned() == 0 && read.stepsToday() == 0);
    }
}

void testGrowth()
{
    Pet pet;
    pet.grow(3);
    CHECK(pet.stage() == Stage::Egg);
    pet = hatched();
    pet.grow(2);
    CHECK(pet.day() == 3 && pet.stage() == Stage::Young);
    Pet read;
    read.load(pet.save());
    CHECK(read.day() == 3 && read.save() == pet.save());
}

void testBerries()
{
    using pet::Berries;
    float still  = 0.0F;
    float chased = 0.0F;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        for (const bool chase : {false, true}) {
            Berries game;
            CHECK(!game.playing() && game.step(0.1F, 1.0F) == Berries::Nothing);
            game.start(seed);
            int steps = 0;
            while (game.playing()) {
                // The lowest berry that it can still reach.
                float tilt = 0.0F;
                float low  = 1000.0F;
                for (const auto& item : game.items()) {
                    if (chase && item.flying && !item.chili && item.y > Berries::Mouth && item.y < low) {
                        low  = item.y;
                        tilt = std::clamp((item.x - game.x()) / 20.0F, -1.0F, 1.0F);
                    }
                }
                game.step(1.0F / 30.0F, tilt);
                CHECK(std::abs(game.x()) <= Berries::Reach);
                CHECK(++steps < 700);
            }
            (chase ? chased : still) += static_cast<float>(game.eaten()) / 200.0F;
        }
    }
    std::printf("berries: %.1f standing still, %.1f running\n", static_cast<double>(still),
                static_cast<double>(chased));
    CHECK(still < 8.0F && chased > 12.0F && chased > still * 2.0F);
}

void testCups()
{
    using pet::Cups;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        Cups cups;
        CHECK(cups.phase() == Cups::Phase::Over && !cups.choose(0));
        cups.start(seed);
        int steps = 0;
        int asked = 0;
        while (cups.phase() != Cups::Phase::Over) {
            cups.step(1.0F / 30.0F);
            float sum = 0.0F;
            for (int cup = 0; cup < Cups::Count; ++cup) {
                CHECK(cups.placeOf(cup) >= 0.0F && cups.placeOf(cup) <= 2.0F);
                CHECK(cups.liftOf(cup) >= 0.0F && cups.liftOf(cup) <= 1.0F);
                sum += cups.placeOf(cup);
            }
            CHECK(std::abs(sum - 3.0F) < 0.001F);
            if (cups.phase() == Cups::Phase::Choose) {
                const int place = static_cast<int>(std::lround(cups.placeOf(cups.berry())));
                const bool good = asked % 2 == 0;
                CHECK(!cups.choose(3) && !cups.choose(-1));
                CHECK(cups.choose(good ? place : (place + 1) % 3) && cups.right() == good && !cups.choose(place));
                ++asked;
            }
            CHECK(++steps < 3000);
        }
        CHECK(asked == Cups::Rounds && cups.found() == 3);
    }
}

}  // namespace

int main()
{
    testHome();
    testGrowth();
    testBerries();
    testCups();
    testSlide();
    testGame();
    testDizzy();
    testCradle();
    testAnyHand();
    testCalendar();
    testTime();
    testClock();
    testCare();
    testSave();
    return finish();
}
