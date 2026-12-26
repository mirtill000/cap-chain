/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "camera.h"

#include <cstddef>
#include <cstdint>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace flight {

struct Colors {
    std::uint32_t sky    = 0xCDE7F7;
    std::uint32_t haze   = 0xE9F5FB;
    std::uint32_t ground = 0xBFE3B4;
};

// Fills the whole screen.
void drawLandscape(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Colors& colors);
// A flat shape with up to six corners, without hollows: runways, fields, roofs.
void drawShape(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Point* corners, std::size_t count,
               std::uint32_t color);
void drawTree(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Point& base, float height, std::uint32_t leaves,
              std::uint32_t trunk);
// Trees and fields that never end, around a place. The same ones are found again there. Nothing where keepClear says
// so.
void drawCountry(lgfx::LGFX_Sprite& canvas, const Camera& camera, float x, float y,
                 bool (*keepClear)(float x, float y) = nullptr);
void drawCloud(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Point& center, float size, std::uint32_t color);

}  // namespace flight
