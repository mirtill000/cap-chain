/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "weather_data.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <apps/common/calendar/calendar.h>
#include <cmath>
#include <cstdio>

namespace weather {

namespace {

constexpr std::int64_t MinutesPerDay = 24 * 60;

// WMO weather interpretation codes, as documented by Open-Meteo.
Sky skyOf(int code)
{
    if (code <= 1) {
        return Sky::Clear;
    }
    if (code == 2) {
        return Sky::PartlyCloudy;
    }
    if (code == 45 || code == 48) {
        return Sky::Fog;
    }
    if (code >= 51 && code <= 57) {
        return Sky::Drizzle;
    }
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) {
        return Sky::Rain;
    }
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
        return Sky::Snow;
    }
    if (code >= 95) {
        return Sky::Storm;
    }
    return Sky::Cloudy;
}

// Sakamoto's method; YYYY-MM-DD.
bool weekdayOf(const char* date, int& weekday)
{
    int year  = 0;
    int month = 0;
    int day   = 0;
    if (date == nullptr || std::sscanf(date, "%4d-%2d-%2d", &year, &month, &day) != 3 || month < 1 || month > 12 ||
        day < 1 || day > 31 || year < 2000) {
        return false;
    }
    constexpr int Offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    year -= month < 3 ? 1 : 0;
    weekday = (year + year / 4 - year / 100 + year / 400 + Offsets[month - 1] + day) % 7;
    return true;
}

bool validPlace(const Place& place)
{
    return !place.name.empty() && std::abs(place.latitude) <= 90.0 && std::abs(place.longitude) <= 180.0;
}

int rounded(double value)
{
    return static_cast<int>(std::lround(std::clamp(value, -999.0, 999.0)));
}

// Of a text such as 2026-12-26T14:15. 0 when it is not one.
std::int64_t minutesOf(const std::string& time)
{
    int year   = 0;
    int month  = 0;
    int day    = 0;
    int hour   = 0;
    int minute = 0;
    if (std::sscanf(time.c_str(), "%4d-%2d-%2dT%2d:%2d", &year, &month, &day, &hour, &minute) != 5 || month < 1 ||
        month > 12 || day < 1 || day > 31) {
        return 0;
    }
    return static_cast<std::int64_t>(common::daysSinceEpoch(year, month, day)) * MinutesPerDay + hour * 60 + minute;
}

}  // namespace

std::string searchUrl(std::string_view name)
{
    std::string url = "https://geocoding-api.open-meteo.com/v1/search?count=5&language=en&format=json&name=";
    for (const char character : name) {
        if ((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
            (character >= '0' && character <= '9')) {
            url += character;
        } else {
            char text[4] = {};
            std::snprintf(text, sizeof(text), "%%%02X", static_cast<unsigned>(static_cast<unsigned char>(character)));
            url += text;
        }
    }
    return url;
}

std::string forecastUrl(const Place& place)
{
    char url[320] = {};
    // Two decimals, about one kilometer, are enough.
    std::snprintf(url, sizeof(url),
                  "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
                  "&current=temperature_2m,weather_code,wind_speed_10m,is_day"
                  "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=3",
                  place.latitude, place.longitude);
    return url;
}

bool parsePlaces(const std::string& json, std::vector<Place>& places)
{
    places.clear();
    JsonDocument document;
    if (deserializeJson(document, json) != DeserializationError::Ok || !document.is<JsonObject>()) {
        return false;
    }
    // The list is missing when nothing was found.
    for (const JsonObjectConst entry : document["results"].as<JsonArrayConst>()) {
        Place place;
        place.name          = entry["name"] | "";
        place.latitude      = entry["latitude"] | 1000.0;
        place.longitude     = entry["longitude"] | 1000.0;
        place.region        = entry["admin1"] | "";
        const char* country = entry["country"] | "";
        if (*country != '\0') {
            place.region += (place.region.empty() ? "" : ", ") + std::string(country);
        }
        if (validPlace(place)) {
            places.push_back(std::move(place));
        }
    }
    return true;
}

bool parseForecast(const std::string& json, Forecast& forecast)
{
    JsonDocument document;
    if (deserializeJson(document, json) != DeserializationError::Ok) {
        return false;
    }
    const JsonObjectConst current = document["current"];
    const JsonObjectConst daily   = document["daily"];
    if (!current["temperature_2m"].is<double>() || !current["weather_code"].is<int>()) {
        return false;
    }
    Forecast result;
    result.temperature     = rounded(current["temperature_2m"]);
    result.wind            = rounded(current["wind_speed_10m"] | 0.0);
    result.night           = (current["is_day"] | 1) == 0;
    result.sky             = skyOf(current["weather_code"]);
    const std::string time = current["time"] | "";
    result.time            = time.size() >= 16 ? time.substr(11, 5) : "";
    result.minutes         = minutesOf(time);
    for (std::size_t index = 0; index < result.days.size(); ++index) {
        auto& day = result.days[index];
        if (!weekdayOf(daily["time"][index], day.weekday) || !daily["temperature_2m_max"][index].is<double>() ||
            !daily["temperature_2m_min"][index].is<double>() || !daily["weather_code"][index].is<int>()) {
            return false;
        }
        day.maximum = rounded(daily["temperature_2m_max"][index]);
        day.minimum = rounded(daily["temperature_2m_min"][index]);
        day.sky     = skyOf(daily["weather_code"][index]);
    }
    forecast = std::move(result);
    return true;
}

Outlook outlookAt(const Forecast& forecast, std::int64_t minutes)
{
    // The clock of the device may be a little behind.
    constexpr std::int64_t Early = 15;
    constexpr std::int64_t Fresh = 2 * 60;

    Outlook outlook;
    const std::int64_t age = minutes - forecast.minutes;
    const std::int64_t day = minutes / MinutesPerDay - forecast.minutes / MinutesPerDay;
    if (forecast.minutes <= 0 || age < -Early || day >= static_cast<std::int64_t>(forecast.days.size())) {
        return outlook;
    }
    const auto& today   = forecast.days[static_cast<std::size_t>(std::max<std::int64_t>(day, 0))];
    outlook.kind        = age <= Fresh ? Outlook::Kind::Now : Outlook::Kind::Today;
    outlook.temperature = forecast.temperature;
    outlook.maximum     = today.maximum;
    outlook.minimum     = today.minimum;
    outlook.night       = age <= Fresh && forecast.night;
    outlook.sky         = age <= Fresh ? forecast.sky : today.sky;
    return outlook;
}

std::string savePlace(const Place& place)
{
    JsonDocument document;
    document["name"]   = place.name;
    document["region"] = place.region;
    document["lat"]    = place.latitude;
    document["lon"]    = place.longitude;
    std::string json;
    serializeJson(document, json);
    return json;
}

bool loadPlace(const std::string& json, Place& place)
{
    JsonDocument document;
    if (json.empty() || deserializeJson(document, json) != DeserializationError::Ok) {
        return false;
    }
    Place loaded;
    loaded.name      = document["name"] | "";
    loaded.region    = document["region"] | "";
    loaded.latitude  = document["lat"] | 1000.0;
    loaded.longitude = document["lon"] | 1000.0;
    if (!validPlace(loaded)) {
        return false;
    }
    place = std::move(loaded);
    return true;
}

const char* skyName(Sky sky, bool night)
{
    switch (sky) {
        case Sky::Clear:
            return night ? "Clear" : "Sunny";
        case Sky::PartlyCloudy:
            return "Partly cloudy";
        case Sky::Fog:
            return "Fog";
        case Sky::Drizzle:
            return "Drizzle";
        case Sky::Rain:
            return "Rain";
        case Sky::Snow:
            return "Snow";
        case Sky::Storm:
            return "Storm";
        default:
            return "Cloudy";
    }
}

}  // namespace weather
