/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_alarms/alarm_rules.h>
#include <apps/app_alarms/stop_task.h>
#include <cmath>
#include <apps/common/calendar/calendar.h>

using namespace alarms;

namespace {

std::int64_t at(int day, int hour, int minute)
{
    // 21 December 2026 is a Monday.
    return static_cast<std::int64_t>(common::daysSinceEpoch(2026, 12, day)) * 24 * 60 + hour * 60 + minute;
}

void testRepeat()
{
    Alarm alarm{7, 30, Repeat::EveryDay, true};
    CHECK(ringsBetween(alarm, at(21, 7, 29), at(21, 7, 30)));
    CHECK(!ringsBetween(alarm, at(21, 7, 30), at(21, 7, 31)));
    CHECK(!ringsBetween(alarm, at(21, 7, 28), at(21, 7, 29)));
    // An app that kept the device busy.
    CHECK(ringsBetween(alarm, at(21, 7, 27), at(21, 7, 32)));
    // A clock that was set, forwards and backwards.
    CHECK(!ringsBetween(alarm, at(21, 6, 0), at(21, 8, 0)));
    CHECK(!ringsBetween(alarm, at(21, 8, 0), at(21, 7, 30)));
    CHECK(!ringsBetween(alarm, at(21, 7, 30), at(21, 7, 30)));
    alarm.on = false;
    CHECK(!ringsBetween(alarm, at(21, 7, 29), at(21, 7, 30)));

    int weekdays = 0;
    int weekends = 0;
    for (int day = 21; day < 28; ++day) {
        const bool weekday = ringsBetween({0, 0, Repeat::Weekdays, true}, at(day, 0, 0) - 1, at(day, 0, 0));
        const bool weekend = ringsBetween({0, 0, Repeat::Weekend, true}, at(day, 0, 0) - 1, at(day, 0, 0));
        CHECK(weekday == (day < 26));
        CHECK(weekend != weekday);
        weekdays += weekday ? 1 : 0;
        weekends += weekend ? 1 : 0;
    }
    CHECK(weekdays == 5 && weekends == 2);

    // Each day only once, minute after minute.
    int rings = 0;
    for (std::int64_t minute = at(21, 0, 0); minute < at(28, 0, 0); ++minute) {
        rings += ringsBetween({7, 30, Repeat::EveryDay, true}, minute, minute + 1) ? 1 : 0;
    }
    CHECK(rings == 7);
}

void testTexts()
{
    Saved saved;
    saved.alarms.push_back({7, 30, Repeat::Weekdays, true});
    saved.alarms.push_back({18, 5, Repeat::Once, true, NoNote, "12 eggs, caff\xC3\xA8"});
    saved.alarms.push_back({9, 0, Repeat::EveryDay, true, NoNote, "Pills"});
    const Saved read = parse(serialize(saved));
    CHECK(read.alarms == saved.alarms);
    CHECK(parse("R 18:00 0 \nR 18:00 0\nR 25:00 0 x\nR 18:00 9 x\n").alarms.empty());
    CHECK(canAddReminder(saved) && canAddAlarm(saved));
    std::size_t index = 1;
    endOnce(saved, index);
    CHECK(index == 1 && saved.alarms.size() == 2 && saved.alarms[1].text == "Pills");
    for (int count = 0; count < 4; ++count) {
        CHECK(canAddReminder(saved));
        saved.alarms.push_back({9, count, Repeat::Once, true, NoNote, "x"});
    }
    CHECK(!canAddReminder(saved) && canAddAlarm(saved));
    CHECK(parse(serialize(saved) + "R 10:00 0 one more\n").alarms.size() == saved.alarms.size());
}

void testLeft()
{
    CHECK(minutesToRing({7, 30, Repeat::EveryDay, true}, at(21, 7, 0)) == 30);
    CHECK(minutesToRing({7, 30, Repeat::Once, true}, at(21, 7, 30)) == 24 * 60);
    // Friday evening.
    CHECK(minutesToRing({7, 0, Repeat::Weekdays, true}, at(25, 19, 0)) == (2 * 24 + 12) * 60);
    // Sunday, after it rang.
    CHECK(minutesToRing({7, 0, Repeat::Weekend, true}, at(27, 7, 0)) == 6 * 24 * 60);
    CHECK(!minutesToRing({7, 0, Repeat::Once, false}, at(21, 7, 0)));
}

// The device was off.
void testPast()
{
    Saved saved;
    CHECK(!nextRing(saved, at(21, 7, 0)));
    saved.alarms = {{8, 0, Repeat::EveryDay, true}, {7, 30, Repeat::Weekdays, true}, {7, 10, Repeat::Once, false}};
    CHECK(nextRing(saved, at(21, 7, 0)) == at(21, 7, 30));
    CHECK(nextRing(saved, at(21, 7, 30)) == at(21, 8, 0));
    CHECK(nextRing(saved, at(25, 8, 0)) == at(26, 8, 0));

    const Alarm weekdays{7, 30, Repeat::Weekdays, true};
    CHECK(lastRing(weekdays, at(21, 7, 30), at(21, 7, 30)) == at(21, 7, 30));
    CHECK(!lastRing(weekdays, at(21, 7, 31), at(22, 7, 29)));
    CHECK(lastRing(weekdays, at(21, 7, 30), at(23, 12, 0)) == at(23, 7, 30));
    // Sunday: the last one was on Friday.
    CHECK(lastRing(weekdays, at(21, 7, 30), at(27, 12, 0)) == at(25, 7, 30));
    CHECK(!lastRing(weekdays, at(26, 7, 30), at(27, 12, 0)));
    // It rings only the first time, days ago.
    CHECK(lastRing({7, 30, Repeat::Once, true}, at(21, 7, 30), at(25, 12, 0)) == at(21, 7, 30));
    CHECK(!lastRing({7, 30, Repeat::EveryDay, false}, at(21, 7, 30), at(25, 12, 0)));
    CHECK(!lastRing(weekdays, at(23, 0, 0), at(21, 0, 0)));
    CHECK(!lastRing(weekdays, 0, at(21, 0, 0)));
}

void testSave()
{
    Saved saved;
    saved.timerMinutes[0] = 25;
    saved.timerMinutes[2] = 6;
    saved.timerKind       = 2;
    saved.alarms          = {{7, 5, Repeat::Weekdays, true}, {23, 59, Repeat::Once, false}};
    const auto loaded     = parse(serialize(saved));
    CHECK(loaded.timerMinutes[0] == 25 && loaded.timerMinutes[1] == TimerKinds[1].minutes &&
          loaded.timerMinutes[2] == 6 && loaded.timerKind == 2);
    CHECK(loaded.alarms == saved.alarms);

    CHECK(parse("").alarms.empty() && parse("").timerMinutes[0] == 10);
    for (const char* damaged : {"T 0", "T 100", "T -5", "T", "A", "A 24:00 0 1", "A 07:60 0 1", "A 07:00 4 1",
                                "A 07:00 -1 1", "A 7", "\n\n\n", "\xFF\xFE", "A 99999999999:1 1 1"}) {
        const auto result = parse(damaged);
        CHECK(result.alarms.empty() && result.timerMinutes == usualTimerMinutes());
    }
    // The good lines stay.
    CHECK(parse("A 07:00 9 1\nA 08:00 1 1\nT 5").alarms.size() == 1);
    std::string many;
    for (int index = 0; index < 20; ++index) {
        many += "A 08:00 1 1\n";
    }
    CHECK(parse(many).alarms.size() == MaximumAlarms);
}

void testCountdown()
{
    Countdown timer;
    CHECK(!timer.finished(5));
    // Across the end of the 32 bits.
    const std::uint32_t start = 0xFFFFFF00U;
    timer.start(120000, start);
    CHECK(timer.remaining(start + 1000) == 119000);
    timer.pause(start + 20000);
    CHECK(timer.remaining(start + 500000) == 100000);
    CHECK(!timer.finished(start + 500000));
    timer.resume(start + 500000);
    CHECK(timer.remaining(start + 510000) == 90000);
    timer.addMinutes(1, start + 510000);
    CHECK(timer.remaining(start + 510000) == 150000);
    CHECK(timer.total() == 150000);
    timer.addMinutes(-1, start + 510000);
    timer.addMinutes(-1, start + 510000);
    // It never ends early because of a key.
    timer.addMinutes(-1, start + 510000);
    CHECK(timer.remaining(start + 510000) == 30000);
    for (int count = 0; count < 200; ++count) {
        timer.addMinutes(1, start + 510000);
    }
    CHECK(timer.remaining(start + 510000) == 99U * 60000U);
    CHECK(!timer.finished(start + 510000 + 99U * 60000U - 1));
    CHECK(timer.finished(start + 510000 + 99U * 60000U));
    CHECK(timer.late(start + 510000 + 99U * 60000U + 7) == 7);
    timer.stop();
    CHECK(timer.state() == Countdown::State::Stopped);
}

void testTimers()
{
    // Out of range, or of a kind that does not exist.
    const Saved damaged = parse("M 0 5\nM 1 0\nM 1 100\nM 11 5\nM 3\nK 11\nK -1\nT 7");
    CHECK(damaged.timerKind == 0 && damaged.timerMinutes[0] == 7);
    CHECK(damaged.timerMinutes[1] == TimerKinds[1].minutes && damaged.timerMinutes[3] == TimerKinds[3].minutes);

    Timers timers;
    const auto pasta = timers.start("Pasta", 9000, 0);
    const auto eggs  = timers.start("Eggs", 8000, 500);
    const auto oven  = timers.start("Oven", 30000, 1000);
    CHECK(pasta && eggs && oven && !timers.full());
    CHECK(!timers.finish(8499));
    // Two have ended: first the one that ended first, even if it started later.
    CHECK(timers.finish(9500) == "Eggs");
    CHECK(timers.finish(9500) == "Pasta");
    CHECK(!timers.finish(9500));
    CHECK(timers.find(*eggs) == nullptr);
    // A paused one does not end.
    timers.find(*oven)->pause(10000);
    CHECK(!timers.finish(100000));
    for (int count = 0; count < 4; ++count) {
        CHECK(timers.start("Tea", 1000, 0).has_value());
    }
    CHECK(timers.full() && !timers.start("Tea", 1000, 0));
    timers.again("Pasta", 1000, 0);
    CHECK(timers.all().size() == Timers::Maximum + 1 && timers.all().back().id != *pasta);
    timers.remove(*oven);
    CHECK(timers.find(*oven) == nullptr && timers.full());
}

void testWaking()
{
    Saved saved;
    saved.alarms.push_back({6, 15, Repeat::Weekdays, true});
    // The text of the older versions does not change.
    CHECK(serialize(saved).find('W') == std::string::npos);
    CHECK(parse(serialize(saved)).stopWith == StopWith::Button);
    saved.wakeUp    = WakeUp::Gentle;
    saved.stopWith  = StopWith::Level;
    const auto read = parse(serialize(saved));
    CHECK(read.wakeUp == WakeUp::Gentle && read.stopWith == StopWith::Level && read.alarms.size() == 1);
    CHECK(parse("W 7 1\n").stopWith == StopWith::Button);

    // Reminders have their own places.
    Saved full;
    for (int count = 0; count < 7; ++count) {
        if (canAddAlarm(full)) {
            full.alarms.push_back({7, count});
        }
    }
    CHECK(full.alarms.size() == MaximumAlarms);
    setReminder(full, 2, Alarm{18, 30});
    setReminder(full, 2, Alarm{19, 45});
    CHECK(full.alarms.size() == MaximumAlarms + 1);
    CHECK(reminderOf(full, 2)->hour == 19 && reminderOf(full, 1) == nullptr && reminderOf(full, NoNote) == nullptr);
    CHECK(parse(serialize(full)).alarms == full.alarms);
    CHECK(parse("N 18:00 0 3\nN 18:00 0 -1\n").alarms.empty());
    std::size_t index = 0;
    endOnce(full, index);
    CHECK(index == 1 && !full.alarms[0].on);
    index = MaximumAlarms;
    endOnce(full, index);
    CHECK(index == MaximumAlarms && full.alarms.size() == MaximumAlarms);

    constexpr float Frame = 0.02F;
    const motion::Vector flat{0.0F, 0.0F, 1.0F};
    const motion::Vector upright{0.0F, -1.0F, 0.0F};
    StopTask shake(StopWith::Shake);
    for (int step = 0; step < 1000; ++step) {
        shake.step(flat, flat, Frame);
        shake.step(flat, {}, Frame);
    }
    CHECK(shake.progress() == 0.0F);
    // Three shakes each second, there and back.
    int steps = 0;
    for (; steps < 1000 && !shake.done(); ++steps) {
        const float force = 2.0F * std::sin(static_cast<float>(steps) * Frame * 6.2832F * 3.0F);
        shake.step(flat, {force, 0.0F, 1.0F}, Frame);
    }
    CHECK(shake.done() && steps > 50 && steps < 300);

    StopTask level(StopWith::Level);
    for (int step = 0; step < 1000; ++step) {
        level.step(flat, flat, Frame);
    }
    // It was on the table all the time.
    CHECK(level.progress() == 0.0F);
    level.step(upright, upright, Frame);
    for (int step = 0; step < 200; ++step) {
        level.step(flat, flat, Frame);
    }
    const float half = level.progress();
    CHECK_NEAR(half, 0.5, 0.02);
    level.step(upright, upright, 1.0F);
    CHECK(level.progress() < half);
    for (int step = 0; step < 300; ++step) {
        level.step(flat, flat, Frame);
    }
    CHECK(level.done());
}

}  // namespace

int main()
{
    testWaking();
    testRepeat();
    testTexts();
    testLeft();
    testPast();
    testSave();
    testCountdown();
    testTimers();
    return finish();
}
