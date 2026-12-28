/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "polygon.h"

#include <cstdint>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace gfx {

// With soft edges, on what is already drawn. Parts out of the canvas are cut.
void fillPolygon(lgfx::LGFX_Sprite& canvas, const Polygon& polygon, std::uint32_t color);

}  // namespace gfx
