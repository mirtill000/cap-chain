/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <M5GFX.h>
#include <assets/gfx_image.h>
#include <cstddef>
#include <cstdint>

namespace gfx {

// Up to 240 pixels wide. Parts out of the canvas are cut.
void drawImage(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y);

// An icon of the menu, whose background takes another color.
void drawIcon(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y, std::uint32_t background);
// The same change in a row of pixels.
void replaceIconBackground(std::uint16_t* pixels, std::size_t count, std::uint32_t background);

}  // namespace gfx
