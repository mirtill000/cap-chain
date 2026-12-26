/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace weather {

struct Place {
    std::string name;
    std::string region;
    double latitude  = 0.0;
    double longitude = 0.0;
};

enum class Sky : std::uint8_t {
    Clear,
    PartlyCloudy,
    Cloudy,
    Fog,
    Drizzle,
    Rain,
    Snow,
    Storm,
};

struct Day {
    // Sunday is 0.
    int weekday = 0;
    int maximum = 0;
    int minimum = 0;
    Sky sky     = Sky::Clear;
};

struct Forecast {
    int temperature = 0;
    int wind        = 0;
    bool night      = false;
    Sky sky         = Sky::Clear;
    // Local time of the place, HH:MM.
    std::string time;
    // The same as minutes from 1 January 1970.
    std::int64_t minutes = 0;
    std::array<Day, 3> days;
};

// What an old forecast still tells at a later time.
struct Outlook {
    enum class Kind : std::uint8_t {
        // Too old, or of the future.
        None,
        Now,
        Today,
    };

    Kind kind       = Kind::None;
    int temperature = 0;
    int maximum     = 0;
    int minimum     = 0;
    bool night      = false;
    Sky sky         = Sky::Clear;
};

inline constexpr std::size_t MaximumAnswerSize = 8192;

// Where the place and its last forecast are saved.
inline constexpr char PlaceKey[]    = "weather_place";
inline constexpr char ForecastKey[] = "weather_last";

// Open-Meteo addresses and answers.
std::string searchUrl(std::string_view name);
std::string forecastUrl(const Place& place);
bool parsePlaces(const std::string& json, std::vector<Place>& places);
bool parseForecast(const std::string& json, Forecast& forecast);
// The time is in minutes, as in the forecast.
Outlook outlookAt(const Forecast& forecast, std::int64_t minutes);

std::string savePlace(const Place& place);
bool loadPlace(const std::string& json, Place& place);

const char* skyName(Sky sky, bool night);

}  // namespace weather
