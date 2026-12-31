/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "defuse_rules.h"

#include <M5GFX.h>

namespace defuse {

std::uint32_t colorOf(Color color);
// About 28 pixels wide, around its middle.
void drawSymbol(lgfx::LGFX_Sprite& canvas, Symbol symbol, int x, int y, std::uint32_t color, std::uint32_t background);

}  // namespace defuse
