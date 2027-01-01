/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace gfx {

struct DiscGround {
    // The disc can be much larger than the canvas, and its center out of it. A radius of 20 or more.
    float x      = 0.0F;
    float y      = 0.0F;
    float radius = 0.0F;
    // Around the disc.
    float border          = 0.0F;
    std::uint32_t inside  = 0;
    std::uint32_t edge    = 0;
    std::uint32_t outside = 0;
};

// Every pixel of the canvas, once: the disc, its soft border and what is around.
void fillDiscGround(lgfx::LGFX_Sprite& canvas, const DiscGround& ground);

}  // namespace gfx
