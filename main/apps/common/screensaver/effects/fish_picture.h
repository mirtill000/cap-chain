/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/gfx/polygon.h>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace aquarium {

inline constexpr int OwnFish = 5;

// Places on the fish are fractions of its half length: along goes to the nose, up to the back.
struct FishPose {
    gfx::Point center;
    // On the screen, one half length to the nose and one to the back.
    gfx::Point along;
    gfx::Point up;
    float size = 14.0F;
    // Radians of the tail.
    float swing = 0.0F;
    // From 0 to 1.
    float fear = 0.0F;
    // How dark the water is, from 0 to 1.
    float shade = 0.0F;
};

// The kinds are the fish that are always there, then those of Gone Fishing in their order.
void drawFish(lgfx::LGFX_Sprite& canvas, int kind, const FishPose& pose);

}  // namespace aquarium
