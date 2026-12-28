/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_alarms/alarm_service.h>
#include <hal/hal.h>

using namespace alarms;
using Answer = RingView::Answer;

namespace {

constexpr std::uint32_t Seven = 7 * 3600;

Alarm daily(int hour, int minute)
{
    Alarm alarm;
    alarm.hour   = hour;
    alarm.minute = minute;
    alarm.repeat = Repeat::EveryDay;
    return alarm;
}

// A service of its own, from a clean memory, with these alarms.
struct Device {
    explicit Device(std::vector<Alarm> alarms)
    {
        GetHAL().texts.clear();
        RingView::rings.clear();
        service.start();
        set(std::move(alarms));
    }
    void set(std::vector<Alarm> alarms)
    {
        Saved saved;
        saved.alarms = std::move(alarms);
        service.save(saved);
    }
    // The seconds of the day, with the same answer to all that rings. Held means that a recording is running.
    void run(std::uint32_t from, std::uint32_t until, Answer answer, bool held = false)
    {
        RingView::answer = answer;
        for (std::uint32_t second = from; second < until; ++second) {
            GetHAL().seconds = second;
            if (held) {
                service.hold();
            }
            service.update(second * 1000);
        }
    }
    bool rang(std::size_t index, const char* title, std::uint32_t seconds) const
    {
        return index < RingView::rings.size() && RingView::rings[index].title == title &&
               RingView::rings[index].seconds == seconds;
    }

    Service service;
};

void testTwoSnoozes()
{
    Device device({daily(7, 0), daily(7, 2)});
    device.run(Seven - 60, Seven + 150, Answer::Later);
    CHECK(device.service.snoozing());
    device.run(Seven + 150, Seven + 1200, Answer::Stop);
    CHECK(RingView::rings.size() == 4);
    CHECK(device.rang(0, "07:00", Seven));
    CHECK(device.rang(1, "07:02", Seven + 120));
    CHECK(device.rang(2, "07:00", Seven + 300));
    CHECK(device.rang(3, "07:02", Seven + 420));
    CHECK(!device.service.snoozing());
}

void testChangedAlarms()
{
    Alarm once  = daily(7, 0);
    once.repeat = Repeat::Once;
    for (const Alarm& alarm : {daily(7, 0), once}) {
        // Deleted.
        Device deleted({alarm, daily(9, 0)});
        deleted.run(Seven - 60, Seven + 60, Answer::Later);
        CHECK(deleted.service.snoozing());
        deleted.set({daily(9, 0)});
        CHECK(!deleted.service.snoozing());
        deleted.run(Seven + 60, Seven + 900, Answer::Stop);
        CHECK(RingView::rings.size() == 1);

        // Another one changes: this one still waits.
        Device other({alarm, daily(9, 0)});
        other.run(Seven - 60, Seven + 60, Answer::Later);
        Alarm same = alarm;
        same.on    = alarm.repeat != Repeat::Once;
        other.set({same, daily(10, 0)});
        other.run(Seven + 60, Seven + 900, Answer::Stop);
        CHECK(RingView::rings.size() == 2);
        CHECK(other.rang(1, "07:00", Seven + 300));
    }
    // Turned off, and moved to another time.
    Alarm off = daily(7, 0);
    off.on    = false;
    for (const Alarm& changed : {off, daily(8, 0)}) {
        Device device({daily(7, 0)});
        device.run(Seven - 60, Seven + 60, Answer::Later);
        device.set({changed});
        device.run(Seven + 60, Seven + 900, Answer::Stop);
        CHECK(RingView::rings.size() == 1);
    }
}

void testTimerAndAlarm()
{
    // The timer ends ten seconds before the alarm, during a recording.
    Device device({daily(7, 0)});
    device.service.timers().start("Pasta", 50000, (Seven - 60) * 1000);
    device.run(Seven - 60, Seven + 10, Answer::Stop, true);
    CHECK(RingView::rings.empty());
    CHECK(device.service.waiting());
    device.run(Seven + 10, Seven + 60, Answer::Stop);
    CHECK(RingView::rings.size() == 2);
    CHECK(device.rang(0, "07:00", Seven + 10));
    CHECK(device.rang(1, "Time is up", Seven + 11) || device.rang(1, "Time is up", Seven + 10));
    CHECK(!device.service.waiting());

    // A timer alone, with more minutes.
    Device alone({});
    alone.service.timers().start("Tea", 30000, Seven * 1000);
    alone.run(Seven, Seven + 31, Answer::Later);
    alone.run(Seven + 31, Seven + 900, Answer::Stop);
    CHECK(RingView::rings.size() == 2);
    CHECK(alone.rang(0, "Time is up", Seven + 30));
    CHECK(alone.rang(1, "Time is up", Seven + 330));
    CHECK(RingView::rings[1].subtitle == "Tea");

    // Three timers, two of which end together: each one rings with its name.
    Device kitchen({});
    kitchen.service.timers().start("Pasta", 20000, Seven * 1000);
    kitchen.service.timers().start("Oven", 40000, Seven * 1000);
    kitchen.service.timers().start("Eggs", 20000, Seven * 1000);
    kitchen.run(Seven, Seven + 60, Answer::Stop);
    CHECK(RingView::rings.size() == 3);
    CHECK(RingView::rings[0].subtitle == "Pasta" && RingView::rings[1].subtitle == "Eggs");
    CHECK(RingView::rings[2].subtitle == "Oven" && kitchen.rang(2, "Time is up", Seven + 40));
    CHECK(!kitchen.service.awaited());
}

// Clock steps, from the second before to the second after.
void testClockSteps()
{
    constexpr std::uint32_t Two   = 2 * 3600;
    constexpr std::uint32_t Three = 3 * 3600;
    const auto half_past_two      = daily(2, 30);

    // Daylight saving time starts: 02:30 does not exist, so it rings at 03:00.
    Device spring({half_past_two});
    spring.run(Three - 3700, Two, Answer::Stop);
    spring.run(Three, Three + 7200, Answer::Stop);
    CHECK(RingView::rings.size() == 1);
    CHECK(spring.rang(0, "02:30", Three));

    // It ends: 02:30 comes twice and rings once.
    Device autumn({half_past_two, daily(4, 0)});
    autumn.run(Two - 60, Three, Answer::Stop);
    autumn.run(Two, 4 * 3600 + 60, Answer::Stop);
    CHECK(RingView::rings.size() == 2);
    CHECK(autumn.rang(0, "02:30", Two + 1800));
    CHECK(autumn.rang(1, "04:00", 4 * 3600));

    // In the hour that comes back, a new alarm rings.
    Device late({daily(2, 10)});
    late.run(Two - 60, Three, Answer::Stop);
    late.run(Two, Two + 60, Answer::Stop);
    late.set({daily(2, 40)});
    late.run(Two + 60, Three, Answer::Stop);
    CHECK(RingView::rings.size() == 2);
    CHECK(late.rang(1, "02:40", Two + 2400));

    // The network moves the clock back by seconds, right after the alarm.
    Device corrected({daily(7, 0)});
    corrected.run(Seven - 60, Seven + 5, Answer::Stop);
    corrected.run(Seven - 20, Seven + 120, Answer::Stop);
    CHECK(RingView::rings.size() == 1);

    // Set by hand: back, it rings again; forwards, what is skipped does not ring.
    Device by_hand({daily(7, 0)});
    by_hand.run(Seven - 60, Seven + 60, Answer::Stop);
    ++GetHAL().changes;
    by_hand.run(Seven - 1800, Seven + 60, Answer::Stop);
    CHECK(RingView::rings.size() == 2);
    ++GetHAL().changes;
    by_hand.run(Seven - 1800, Seven - 1700, Answer::Stop);
    ++GetHAL().changes;
    by_hand.run(Seven + 1200, Seven + 1300, Answer::Stop);
    CHECK(RingView::rings.size() == 2);
}

void testAwaited()
{
    // What keeps the device from turning itself off.
    Device alarm({daily(7, 0)});
    alarm.run(Seven - 60, Seven - 30, Answer::Stop);
    CHECK(alarm.service.awaited());

    Device none({});
    none.run(Seven, Seven + 10, Answer::Stop);
    CHECK(!none.service.awaited());
    const int id = *none.service.timers().start("Timer", 30000, (Seven + 10) * 1000);
    CHECK(none.service.awaited());
    none.service.timers().find(id)->pause((Seven + 20) * 1000);
    CHECK(none.service.awaited());
    none.service.timers().remove(id);
    CHECK(!none.service.awaited());
}

}  // namespace

int main()
{
    testTwoSnoozes();
    testChangedAlarms();
    testTimerAndAlarm();
    testClockSteps();
    testAwaited();
    return finish();
}
