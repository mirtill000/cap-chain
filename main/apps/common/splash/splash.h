/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <M5GFX.h>
#include <cstdint>
#include <string>

// What is shown while the device starts.
namespace splash {

// The flat color at the bottom, from PanelY down.
constexpr std::uint32_t PanelColor = 0x6C7FA2;
constexpr std::uint32_t PanelText  = 0xF4F4F5;
constexpr int PanelY               = 184;

// The waves move with the seconds. Without a name, the panel stays empty.
void draw(lgfx::LGFX_Sprite& canvas, float seconds, const std::string& version, bool named = true);

}  // namespace splash
