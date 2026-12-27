/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <optional>
#include <string>

// Lets an app open another one: call openNext() and close. The launcher does the rest.
namespace launcher {

// Once the next app closes, the other opens again.
void openNext(std::string app, std::string back);

// For the launcher, when an app has closed.
std::optional<std::string> takeNextApp();

}  // namespace launcher
