/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "scores.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

// What the games have achieved, in NVS.
namespace scores {

std::optional<int> bestOf(const GameScore& game);

// The day of the clock of the device.
std::int32_t today();
Daily loadDaily();
// Lessons passed, from 0 to FlightLessons.size().
std::size_t loadFlightLessons();

// To be called at the end of each game, before its record is saved. Returns some words when something was achieved.
std::string gameEnded(const char* app, int score);

}  // namespace scores
