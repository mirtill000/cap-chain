/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace aquarium {

// The line between water and air, at every second pixel of the world.
struct WaterLine {
    static constexpr int Reach         = 176;
    static constexpr std::size_t Count = Reach + 1;

    std::array<float, Count> heights{};
    float lowest  = 0.0F;
    float highest = 0.0F;
    // Of the world on the screen.
    float sine   = 0.0F;
    float cosine = 1.0F;
};

// Fills what is below the line with water, over what is already there, and draws its bright edge. Places are not
// rounded: small waves move smoothly.
void drawWater(lgfx::LGFX_Sprite& canvas, const WaterLine& line, std::uint32_t water, std::uint32_t edge);

}  // namespace aquarium
