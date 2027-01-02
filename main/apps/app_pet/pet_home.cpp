/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pet_home.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>

namespace pet {

namespace {

constexpr int MostStars = 9999;
constexpr int MostSteps = 200000;

constexpr std::array<ThingInfo, ThingCount> Infos = {{
    {"Bow", 8, Place::Head},
    {"Flower", 12, Place::Head},
    {"Glasses", 20, Place::Face},
    {"Scarf", 25, Place::Neck},
    {"Cap", 35, Place::Head},
    {"Crown", 120, Place::Head},
    {"Rug", 10, Place::Floor},
    {"Plant", 15, Place::Left},
    {"Balloon", 20, Place::Right},
    {"Picture", 30, Place::Wall},
    {"Lamp", 45, Place::Left},
}};

constexpr Things bit(std::size_t index)
{
    return Things{1} << index;
}

}  // namespace

const ThingInfo& infoOf(Thing thing)
{
    return Infos[static_cast<std::size_t>(thing)];
}

bool isWorn(Thing thing)
{
    return infoOf(thing).place <= Place::Neck;
}

void Home::look(std::int64_t day)
{
    if (day < 0 || day == _day) {
        return;
    }
    _day        = day;
    _steps      = 0;
    _game_stars = 0;
    _grown      = 0;
}

void Home::walk(int steps, std::int64_t day)
{
    look(day);
    if (steps <= 0) {
        return;
    }
    steps  = std::min(steps, MostSteps);
    _steps = std::min(_steps + steps, MostSteps);
    _rest += steps;
    _stars = std::min(_stars + _rest / StepsForStar, MostStars);
    _rest %= StepsForStar;
    const int grown = std::min(_steps / StepsForGrowth, MostGrowth);
    if (grown > _grown) {
        _growth += grown - _grown;
        _grown = grown;
    }
}

int Home::win(int stars, std::int64_t day)
{
    look(day);
    const int given = std::min(std::clamp(stars, 0, MostGameStars - _game_stars), MostStars - _stars);
    _game_stars += given;
    _stars += given;
    return given;
}

int Home::takeGrowth()
{
    const int growth = _growth;
    _growth          = 0;
    return growth;
}

bool Home::buy(Thing thing)
{
    const int price = infoOf(thing).price;
    if (has(_owned, thing) || _stars < price) {
        return false;
    }
    _stars -= price;
    _owned |= bit(static_cast<std::size_t>(thing));
    use(thing, true);
    return true;
}

void Home::use(Thing thing, bool used)
{
    if (!has(_owned, thing)) {
        return;
    }
    for (std::size_t index = 0; index < ThingCount; ++index) {
        if (Infos[index].place == infoOf(thing).place) {
            _used &= ~bit(index);
        }
    }
    if (used) {
        _used |= bit(static_cast<std::size_t>(thing));
    }
}

std::string Home::save() const
{
    char text[128] = {};
    std::snprintf(text, sizeof(text), "1 %d %" PRIu32 " %" PRIu32 " %" PRId64 " %d %d %d %d %d", _stars, _owned, _used,
                  _day, _steps, _game_stars, _grown, _growth, _rest);
    return text;
}

void Home::load(const std::string& text)
{
    *this = {};
    Home saved;
    int version = 0;
    if (std::sscanf(text.c_str(), "%d %d %" SCNu32 " %" SCNu32 " %" SCNd64 " %d %d %d %d %d", &version, &saved._stars,
                    &saved._owned, &saved._used, &saved._day, &saved._steps, &saved._game_stars, &saved._grown,
                    &saved._growth, &saved._rest) != 10) {
        return;
    }
    const auto within = [](int value, int most) { return value >= 0 && value <= most; };
    if (version != 1 || !within(saved._stars, MostStars) || saved._owned >= bit(ThingCount) ||
        (saved._used & ~saved._owned) != 0 || saved._day < -1 || !within(saved._steps, MostSteps) ||
        !within(saved._game_stars, MostGameStars) || !within(saved._grown, MostGrowth) ||
        !within(saved._growth, 1000) || !within(saved._rest, StepsForStar - 1)) {
        return;
    }
    *this = saved;
}

}  // namespace pet
