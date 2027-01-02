/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

// What the steps and the small games give to the pet: days of growth, stars, and things bought with them. Apart from
// the pet itself, whose text and whose visits stay as they were. No dependency on the display or on the hardware.
namespace pet {

inline constexpr char HomeKey[] = "pet_home";

enum class Thing : std::uint8_t {
    Bow,
    Flower,
    Glasses,
    Scarf,
    Cap,
    Crown,
    Rug,
    Plant,
    Balloon,
    Picture,
    Lamp,
};
inline constexpr std::size_t ThingCount = 11;

// Only one thing for each place.
enum class Place : std::uint8_t {
    Head,
    Face,
    Neck,
    Floor,
    Left,
    Right,
    Wall,
};

struct ThingInfo {
    const char* name;
    int price;
    Place place;
};

const ThingInfo& infoOf(Thing thing);
// Worn by the pet, or in its room.
bool isWorn(Thing thing);

// One bit for each thing.
using Things = std::uint32_t;
constexpr bool has(Things things, Thing thing)
{
    return (things >> static_cast<unsigned>(thing) & 1U) != 0;
}

class Home {
public:
    static constexpr int StepsForStar   = 500;
    static constexpr int StepsForGrowth = 4000;
    // A day of walking is worth at most two days more.
    static constexpr int MostGrowth = 2;
    // From the games, in a day.
    static constexpr int MostGameStars = 10;

    // Days count from any beginning. Without a clock the day is negative, and it is still the last one.
    void walk(int steps, std::int64_t day);
    // The stars that it really got.
    int win(int stars, std::int64_t day);
    void look(std::int64_t day);
    // Days to add to the age of the pet, told once.
    int takeGrowth();

    // False when there are not enough stars, or it is already there. What is bought is used at once.
    bool buy(Thing thing);
    void use(Thing thing, bool used);

    int stars() const
    {
        return _stars;
    }
    int stepsToday() const
    {
        return _steps;
    }
    Things owned() const
    {
        return _owned;
    }
    Things used() const
    {
        return _used;
    }

    std::string save() const;
    // Without a text, or with a damaged one, there is nothing yet.
    void load(const std::string& text);

private:
    int _stars        = 0;
    Things _owned     = 0;
    Things _used      = 0;
    std::int64_t _day = -1;
    int _steps        = 0;
    int _game_stars   = 0;
    int _grown        = 0;
    int _growth       = 0;
    // Left over from the last star.
    int _rest = 0;
};

}  // namespace pet
