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

// The launcher opens this app because a button stays down: the app can begin its work at once.
void setOpenedByHold(std::string app);
// For the app that opens. True once.
bool takeOpenedByHold(const std::string& app);

// For the launcher: whether an app is open in its place.
void setAppOpen(bool open);
bool isAppOpen();
// Closes the app without waking the display.
void leaveInTheDark();
// For the launcher. True once.
bool takeLeaveInTheDark();

}  // namespace launcher
