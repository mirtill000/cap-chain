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
    std::array<Day, 3> days;
};

inline constexpr std::size_t MaximumAnswerSize = 8192;

// Open-Meteo addresses and answers.
std::string searchUrl(std::string_view name);
std::string forecastUrl(const Place& place);
bool parsePlaces(const std::string& json, std::vector<Place>& places);
bool parseForecast(const std::string& json, Forecast& forecast);

std::string savePlace(const Place& place);
bool loadPlace(const std::string& json, Place& place);

const char* skyName(Sky sky, bool night);

}  // namespace weather
