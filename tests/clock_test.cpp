/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include "../main/hal/time_sync.h"
#include <apps/app_alarms/real_time.h>
#include <apps/app_settings/time_zones.h>
#include <cstdlib>
#include <set>
#include <string>

namespace {

void useZone(std::string_view zone)
{
    setenv("TZ", std::string(zone).c_str(), 1);
    tzset();
}

std::string_view zoneOf(std::string_view label)
{
    for (const auto& zone : settings::TimeZones) {
        if (zone.label == label) {
            return zone.value;
        }
    }
    return {};
}

std::int64_t at(int year, int month, int day, int hour, int minute = 0)
{
    return static_cast<std::int64_t>(common::daysSinceEpoch(year, month, day)) * 86400 + hour * 3600 + minute * 60;
}

// Hours from UTC, in halves and quarters too.
double offset(int year, int month, int day, int hour)
{
    const auto real = static_cast<std::time_t>(at(year, month, day, hour));
    std::tm parts   = {};
    localtime_r(&real, &parts);
    return static_cast<double>(at(parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min) -
                               real) /
           3600.0;
}

void testZones()
{
    std::set<std::string_view> values;
    for (const auto& zone : settings::TimeZones) {
        CHECK(!zone.label.empty() && !zone.value.empty() && zone.value.size() <= 63);
        CHECK(values.insert(zone.value).second);
    }
    useZone(zoneOf("Rome, Paris, Berlin"));
    CHECK(offset(2027, 1, 15, 12) == 1.0);
    // The last Sundays of March and October, at 01:00 UTC.
    CHECK(offset(2027, 3, 28, 0) == 1.0 && offset(2027, 3, 28, 1) == 2.0);
    CHECK(offset(2027, 10, 31, 0) == 2.0 && offset(2027, 10, 31, 1) == 1.0);
    useZone(zoneOf("New York"));
    CHECK(offset(2027, 1, 15, 12) == -5.0 && offset(2027, 7, 15, 12) == -4.0);
    useZone(zoneOf("Sydney"));
    CHECK(offset(2027, 1, 15, 12) == 11.0 && offset(2027, 7, 15, 12) == 10.0);
    useZone(zoneOf("Kathmandu"));
    CHECK(offset(2027, 1, 15, 12) == 5.75);
    useZone(zoneOf("UTC+02"));
    CHECK(offset(2027, 1, 15, 12) == 2.0 && offset(2027, 7, 15, 12) == 2.0);
}

void testRealTime()
{
    using alarms::realSecondsBetween;
    constexpr std::int64_t Hour = 3600;

    for (const auto& zone : settings::TimeZones) {
        useZone(zone.value);
        CHECK(realSecondsBetween(at(2027, 6, 15, 7), at(2027, 6, 15, 9)) == 2 * Hour);
        CHECK(realSecondsBetween(at(2027, 1, 14, 23), at(2027, 1, 15, 7)) == 8 * Hour);
    }
    useZone(zoneOf("Rome, Paris, Berlin"));
    // One night is an hour shorter, another one an hour longer.
    CHECK(realSecondsBetween(at(2027, 3, 27, 23), at(2027, 3, 28, 7)) == 7 * Hour);
    CHECK(realSecondsBetween(at(2027, 10, 30, 23), at(2027, 10, 31, 7)) == 9 * Hour);
    // Skipped: at 03:00.
    CHECK(realSecondsBetween(at(2027, 3, 28, 1), at(2027, 3, 28, 2, 30)) == Hour);
    // Twice: the first one, and never too late.
    CHECK(realSecondsBetween(at(2027, 10, 31, 1), at(2027, 10, 31, 2, 30)) == Hour + Hour / 2);
    CHECK(realSecondsBetween(at(2027, 10, 31, 2, 30), at(2027, 10, 31, 7)) == 4 * Hour + Hour / 2);
    // South of the equator, and west.
    useZone(zoneOf("Sydney"));
    CHECK(realSecondsBetween(at(2027, 10, 2, 23), at(2027, 10, 3, 7)) == 7 * Hour);
    useZone(zoneOf("New York"));
    CHECK(realSecondsBetween(at(2027, 3, 13, 23), at(2027, 3, 14, 7)) == 7 * Hour);
    CHECK(realSecondsBetween(at(2027, 11, 6, 23), at(2027, 11, 7, 7)) == 9 * Hour);
}

void testSync()
{
    using Step = hal::TimeSync::Step;
    hal::TimeSync sync;
    CHECK(sync.update(0, true, false) == Step::None);
    CHECK(sync.update(10, false, true) == Step::None);
    CHECK(sync.update(20, true, true) == Step::Start);
    CHECK(sync.update(30, true, true) == Step::None);
    // The connection ends without an answer.
    CHECK(sync.update(40, true, false) == Step::Stop);
    CHECK(!sync.age(40));
    CHECK(sync.update(50, true, true) == Step::Start);
    sync.synced(60);
    CHECK(sync.update(70, true, true) == Step::Stop);
    CHECK(sync.age(100) == 40U);
    // Not at each connection.
    constexpr std::uint32_t Hour = 3600 * 1000;
    CHECK(sync.update(5 * Hour, true, true) == Step::None);
    CHECK(sync.update(7 * Hour, true, true) == Step::Start);
    sync.synced(7 * Hour);
    CHECK(sync.update(7 * Hour + 1, true, true) == Step::Stop);

    // Asked by the user right after an answer: once, and only until the next one.
    sync.request(true);
    CHECK(sync.update(7 * Hour + 2, true, false) == Step::None);
    CHECK(sync.update(7 * Hour + 3, true, true) == Step::Start && sync.requested());
    sync.synced(7 * Hour + 4);
    CHECK(!sync.requested() && sync.update(7 * Hour + 5, true, true) == Step::Stop);
    sync.request(true);
    CHECK(sync.update(7 * Hour + 6, true, true) == Step::Start);
    sync.request(false);
    CHECK(sync.update(7 * Hour + 7, true, true) == Step::Stop);

    CHECK(!hal::canSyncTime("UTC0") && !hal::canSyncTime("") && hal::canSyncTime("UTC-1"));
    CHECK(!hal::isPlausibleTime(0) && hal::isPlausibleTime(1798372800));
}

}  // namespace

int main()
{
    testZones();
    testRealTime();
    testSync();
    return finish();
}
