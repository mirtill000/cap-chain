/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <string>

// Rules of the pet, without display or hardware.
namespace pet {

// Where it is saved.
inline constexpr char SavedKey[] = "pet";
// Presses of OK that hatch the egg.
inline constexpr int HatchWarmth = 5;

enum class Stage : std::uint8_t {
    Egg,
    Baby,
    Young,
    Adult,
};

enum class Mood : std::uint8_t {
    Happy,
    Fine,
    Hungry,
    Bored,
    Tired,
    Asleep,
};

enum class Reply : std::uint8_t {
    Done,
    // It already has all it wants.
    Enough,
    TooTired,
    TooHungry,
    Asleep,
};

// It gets hungry, bored and tired with time, but never sick, and it always comes back.
class Pet {
public:
    // Times are seconds of local time. A clock that went back does not count.
    void live(std::int64_t now);

    // True when it hatches.
    bool warm(std::int64_t now);
    Reply feed();
    Reply play();
    // More fun for each time that it caught the ball, up to a limit.
    void enjoy(int catches);
    // As if it were born so many days earlier.
    void grow(int days);
    void sleep();
    void wake();

    Stage stage() const;
    Mood mood() const;
    // The first day is 1.
    int day() const;
    // All from 0 to 100.
    int food() const;
    int fun() const;
    int rest() const;
    int warmth() const
    {
        return _warmth;
    }
    bool asleep() const
    {
        return _asleep;
    }

    std::string save() const;
    // Without a pet, or with a damaged text, there is a new egg.
    void load(const std::string& text);

private:
    void minute();

    std::int64_t _born = 0;
    std::int64_t _seen = 0;
    float _food        = 70.0F;
    float _fun         = 70.0F;
    float _rest        = 90.0F;
    int _warmth        = 0;
    bool _asleep       = false;
};

const char* moodName(Mood mood);

}  // namespace pet
