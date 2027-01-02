/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pet.h"
#include "pet_home.h"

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
    float sway = 0.0F;
    // To the lower side, from -1 to 1: the body leans, and the eyes look there.
    float lean = 0.0F;
    // Radians of its steps. The feet go up in turn when it is not 0.
    float stride    = 0.0F;
    bool dizzy      = false;
    bool eyesClosed = false;
    bool mouthOpen  = false;
};

// Standing on the ground at y, with x in the middle. The size is the width of an adult.
// The things are those that it wears: an egg wears none.
void draw(lgfx::LGFX_Sprite& canvas, const Pet& pet, int x, int y, int size, const Pose& pose, Things things = 0);

// Behind the pet: the ground is at y, with x in the middle. Seconds move what moves.
void drawRoom(lgfx::LGFX_Sprite& canvas, Things things, int x, int y, float seconds);

}  // namespace pet
