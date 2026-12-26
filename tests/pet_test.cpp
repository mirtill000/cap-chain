/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_pet/pet.h>
#include <apps/common/calendar/calendar.h>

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

}  // namespace

int main()
{
    testCalendar();
    testTime();
    testClock();
    testCare();
    testSave();
    return finish();
}
