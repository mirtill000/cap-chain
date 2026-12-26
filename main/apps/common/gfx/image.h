/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <M5GFX.h>
#include <assets/gfx_image.h>

namespace gfx {

// Up to 240 pixels wide. Parts out of the canvas are cut.
void drawImage(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y);

}  // namespace gfx
