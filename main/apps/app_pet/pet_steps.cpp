/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pet_steps.h"

#include "pet.h"
#include "pet_clock.h"

#include <hal/hal.h>
#include <mooncake_log.h>
#include <optional>
#include <string>

namespace pet {

namespace {

constexpr char Tag[]              = "Steps";
constexpr char EnabledKey[]       = "pet_steps";
constexpr std::uint32_t FirstMs   = 5 * 1000;
constexpr std::uint32_t EveryMs   = 10 * 60 * 1000;
constexpr std::int64_t DaySeconds = 24 * 60 * 60;

std::optional<Home> current;
std::optional<bool> enabled;
bool counting = false;
// What the sensor told the last time. It starts again from 0 with the device.
std::uint32_t counted = 0;
std::uint32_t next_at = FirstMs;

bool hatched()
{
    Pet pet;
    pet.load(GetHAL().loadAppText(SavedKey));
    return pet.stage() != Stage::Egg;
}

}  // namespace

Home& home()
{
    if (!current) {
        current.emplace().load(GetHAL().loadAppText(HomeKey));
    }
    return *current;
}

bool saveHome()
{
    const bool saved = GetHAL().saveAppText(HomeKey, home().save());
    if (!saved) {
        mclog::tagError(Tag, "not saved");
    }
    return saved;
}

std::int64_t today()
{
    const std::int64_t seconds = secondsNow(-1);
    return seconds < 0 ? -1 : seconds / DaySeconds;
}

bool stepsEnabled()
{
    if (!enabled) {
        enabled = GetHAL().loadAppText(EnabledKey) != "off";
    }
    return *enabled;
}

bool setStepsEnabled(bool wanted)
{
    if (!GetHAL().saveAppText(EnabledKey, wanted ? "" : "off")) {
        return false;
    }
    // Those made until now still count.
    countSteps();
    enabled = wanted;
    countSteps();
    return true;
}

void countSteps()
{
    const bool wanted = stepsEnabled() && hatched();
    if (wanted != counting) {
        if (!GetHAL().setStepCounting(wanted)) {
            return;
        }
        counting = wanted;
    }
    if (!counting) {
        return;
    }
    const auto count = GetHAL().stepCount();
    if (!count) {
        return;
    }
    // Less than before: the sensor started again.
    const std::uint32_t steps = *count >= counted ? *count - counted : *count;
    counted                   = *count;
    if (steps > 0) {
        home().walk(static_cast<int>(steps), today());
        saveHome();
        mclog::tagInfo(Tag, "{} steps, {} today", steps, home().stepsToday());
    }
}

void updateSteps(std::uint32_t now)
{
    if (static_cast<std::int32_t>(now - next_at) < 0) {
        return;
    }
    next_at = now + EveryMs;
    countSteps();
}

}  // namespace pet
