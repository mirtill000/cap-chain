/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pet.h"

#include <cstdint>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace pet {

struct Pose {
    // Above the ground, as a part of the size.
    float hop = 0.0F;
    // Positive is lower and wider.
    float squash = 0.0F;
    // Sideways, for the egg and for the leaves.
    float sway      = 0.0F;
    bool eyesClosed = false;
    bool mouthOpen  = false;
};

// Standing on the ground at y, with x in the middle. The size is the width of an adult.
void draw(lgfx::LGFX_Sprite& canvas, const Pet& pet, int x, int y, int size, const Pose& pose);

}  // namespace pet
