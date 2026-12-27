/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "next_app.h"

#include <utility>

namespace {

std::optional<std::string> next_app;
std::optional<std::string> back_app;
std::optional<std::string> opened_by_hold;
bool app_open   = false;
bool leave_dark = false;

}  // namespace

namespace launcher {

void openNext(std::string app, std::string back)
{
    next_app = std::move(app);
    back_app = std::move(back);
}

std::optional<std::string> takeNextApp()
{
    if (next_app) {
        return std::exchange(next_app, std::nullopt);
    }
    return std::exchange(back_app, std::nullopt);
}

void setOpenedByHold(std::string app)
{
    opened_by_hold = std::move(app);
}

bool takeOpenedByHold(const std::string& app)
{
    return std::exchange(opened_by_hold, std::nullopt) == app;
}

void setAppOpen(bool open)
{
    app_open = open;
}

bool isAppOpen()
{
    return app_open;
}

void leaveInTheDark()
{
    leave_dark = true;
}

bool takeLeaveInTheDark()
{
    return std::exchange(leave_dark, false);
}

}  // namespace launcher
