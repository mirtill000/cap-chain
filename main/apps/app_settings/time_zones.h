/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <string_view>

namespace settings {

struct TimeZone {
    std::string_view label;
    std::string_view value;
};

// The names inside the values are never shown. The rules are those of the tz database, 2026. The first ones change with
// daylight saving time where it is used; each value is there once, because it is what is saved.
inline constexpr std::array<TimeZone, 65> TimeZones = {{
    {"Honolulu", "HST10"},
    {"Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
    {"Phoenix", "MST7"},
    {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"Mexico City", "CST6"},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {"New York", "EST5EDT,M3.2.0,M11.1.0"},
    {"Santiago", "CLT4CLST,M9.1.6/24,M4.1.6/24"},
    {"Halifax", "AST4ADT,M3.2.0,M11.1.0"},
    {"St. John's", "NST3:30NDT,M3.2.0,M11.1.0"},
    {"Sao Paulo", "BRT3"},
    {"Azores", "AZOT1AZOST,M3.5.0/0,M10.5.0/1"},
    {"London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Rome, Paris, Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Athens, Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Cairo", "EET-2EEST,M4.5.5/0,M10.5.4/24"},
    {"Jerusalem", "IST-2IDT,M3.4.4/26,M10.5.0"},
    {"Johannesburg", "SAST-2"},
    {"Istanbul", "TRT-3"},
    {"Moscow", "MSK-3"},
    {"Tehran", "IRST-3:30"},
    {"Dubai", "GST-4"},
    {"Kabul", "AFT-4:30"},
    {"Karachi", "PKT-5"},
    {"New Delhi", "IST-5:30"},
    {"Kathmandu", "NPT-5:45"},
    {"Dhaka", "BDT-6"},
    {"Yangon", "MMT-6:30"},
    {"Bangkok", "ICT-7"},
    {"Beijing, Singapore", "CST-8"},
    {"Tokyo, Seoul", "JST-9"},
    {"Darwin", "ACST-9:30"},
    {"Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
    {"Brisbane", "AEST-10"},
    {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"UTC-12", "UTC+12"},
    {"UTC-11", "UTC+11"},
    {"UTC-10", "UTC+10"},
    {"UTC-09", "UTC+9"},
    {"UTC-08", "UTC+8"},
    {"UTC-07", "UTC+7"},
    {"UTC-06", "UTC+6"},
    {"UTC-05", "UTC+5"},
    {"UTC-04", "UTC+4"},
    {"UTC-03", "UTC+3"},
    {"UTC-02", "UTC+2"},
    {"UTC-01", "UTC+1"},
    {"UTC", "UTC0"},
    {"UTC+01", "UTC-1"},
    {"UTC+02", "UTC-2"},
    {"UTC+03", "UTC-3"},
    {"UTC+04", "UTC-4"},
    {"UTC+05", "UTC-5"},
    {"UTC+06", "UTC-6"},
    {"UTC+07", "UTC-7"},
    {"UTC+08", "UTC-8"},
    {"UTC+09", "UTC-9"},
    {"UTC+10", "UTC-10"},
    {"UTC+11", "UTC-11"},
    {"UTC+12", "UTC-12"},
    {"UTC+13", "UTC-13"},
    {"UTC+14", "UTC-14"},
}};

}  // namespace settings
