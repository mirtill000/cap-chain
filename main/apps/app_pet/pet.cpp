/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pet.h"

#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstdio>

namespace {

constexpr std::int64_t Minute = 60;
constexpr std::int64_t Day    = 24 * 60 * Minute;
// Nothing changes any more after this long.
constexpr std::int64_t LongestAbsence = 7 * Day;

// Per hour.
constexpr float FoodAwake  = 4.0F;
constexpr float FoodAsleep = 2.0F;
constexpr float FunAwake   = 6.0F;
constexpr float RestAwake  = 6.0F;
constexpr float RestAsleep = 12.5F;
constexpr float Low        = 30.0F;
constexpr float High       = 60.0F;
constexpr float TooLow     = 10.0F;
constexpr float AlmostFull = 95.0F;
constexpr int MostCatches  = 10;
constexpr int YoungFromDay = 3;
constexpr int AdultFromDay = 8;

void change(float& value, float amount)
{
    value = std::clamp(value + amount, 0.0F, 100.0F);
}

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

}  // namespace

namespace pet {

void Pet::minute()
{
    change(_food, -(_asleep ? FoodAsleep : FoodAwake) / 60.0F);
    change(_fun, _asleep ? 0.0F : -FunAwake / 60.0F);
    change(_rest, (_asleep ? RestAsleep : -RestAwake) / 60.0F);
    if (_asleep ? _rest >= 100.0F : _rest <= 0.0F) {
        _asleep = !_asleep;
    }
}

void Pet::live(std::int64_t now)
{
    if (_warmth < HatchWarmth) {
        return;
    }
    if (now < _seen) {
        // The age stays the same too.
        _born += now - _seen;
        _seen = now;
        return;
    }
    const std::int64_t minutes = (now - _seen) / Minute;
    for (std::int64_t passed = 0; passed < std::min(minutes, LongestAbsence / Minute); ++passed) {
        minute();
    }
    _seen += minutes * Minute;
}

bool Pet::warm(std::int64_t now)
{
    if (_warmth >= HatchWarmth || ++_warmth < HatchWarmth) {
        return false;
    }
    _born = now;
    _seen = now;
    return true;
}

Reply Pet::feed()
{
    if (_asleep) {
        return Reply::Asleep;
    }
    if (_food >= AlmostFull) {
        return Reply::Enough;
    }
    change(_food, 25.0F);
    return Reply::Done;
}

Reply Pet::play()
{
    if (_asleep) {
        return Reply::Asleep;
    }
    if (_rest < TooLow) {
        return Reply::TooTired;
    }
    if (_food < TooLow) {
        return Reply::TooHungry;
    }
    if (_fun >= AlmostFull) {
        return Reply::Enough;
    }
    change(_fun, 20.0F);
    change(_rest, -4.0F);
    change(_food, -3.0F);
    return Reply::Done;
}

void Pet::enjoy(int catches)
{
    change(_fun, 2.0F * static_cast<float>(std::clamp(catches, 0, MostCatches)));
}

void Pet::grow(int days)
{
    if (_warmth >= HatchWarmth && days > 0) {
        _born -= days * Day;
    }
}

void Pet::sleep()
{
    _asleep = true;
}

void Pet::wake()
{
    // One that has not rested at all would fall asleep at once.
    _rest   = std::max(_rest, 1.0F);
    _asleep = false;
}

Stage Pet::stage() const
{
    if (_warmth < HatchWarmth) {
        return Stage::Egg;
    }
    return day() >= AdultFromDay ? Stage::Adult : (day() >= YoungFromDay ? Stage::Young : Stage::Baby);
}

Mood Pet::mood() const
{
    if (_asleep) {
        return Mood::Asleep;
    }
    const float lowest = std::min({_food, _fun, _rest});
    if (lowest >= Low) {
        return lowest >= High ? Mood::Happy : Mood::Fine;
    }
    return lowest == _food ? Mood::Hungry : (lowest == _rest ? Mood::Tired : Mood::Bored);
}

int Pet::day() const
{
    return static_cast<int>(std::clamp<std::int64_t>((_seen - _born) / Day, 0, 9998)) + 1;
}

int Pet::food() const
{
    return rounded(_food);
}

int Pet::fun() const
{
    return rounded(_fun);
}

int Pet::rest() const
{
    return rounded(_rest);
}

std::string Pet::save() const
{
    char text[128] = {};
    std::snprintf(text, sizeof(text), "1 %" PRId64 " %" PRId64 " %.2f %.2f %.2f %d %d", _born, _seen,
                  static_cast<double>(_food), static_cast<double>(_fun), static_cast<double>(_rest), _warmth,
                  _asleep ? 1 : 0);
    return text;
}

void Pet::load(const std::string& text)
{
    *this = {};
    Pet saved;
    int version = 0;
    int asleep  = 0;
    if (std::sscanf(text.c_str(), "%d %" SCNd64 " %" SCNd64 " %f %f %f %d %d", &version, &saved._born, &saved._seen,
                    &saved._food, &saved._fun, &saved._rest, &saved._warmth, &asleep) != 8 ||
        version != 1 || saved._born > saved._seen || saved._warmth < 0 || saved._warmth > HatchWarmth) {
        return;
    }
    for (const float value : {saved._food, saved._fun, saved._rest}) {
        if (!(value >= 0.0F && value <= 100.0F)) {
            return;
        }
    }
    saved._asleep = asleep != 0;
    *this         = saved;
}

const char* moodName(Mood mood)
{
    switch (mood) {
        case Mood::Happy:
            return "Happy";
        case Mood::Fine:
            return "Fine";
        case Mood::Hungry:
            return "Hungry";
        case Mood::Bored:
            return "Bored";
        case Mood::Tired:
            return "Tired";
        case Mood::Asleep:
            return "Asleep";
    }
    return "";
}

}  // namespace pet
