/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/gfx/polygon.h>
#include <array>
#include <cmath>

using gfx::Polygon;

namespace {

float areaOf(const Polygon& polygon)
{
    std::array<std::uint8_t, 60> cover{};
    float area = 0.0F;
    for (int row = 0; row < 60; ++row) {
        gfx::coverRow(polygon, row, cover.data(), static_cast<int>(cover.size()));
        for (const auto part : cover) {
            area += static_cast<float>(part) / 255.0F;
        }
    }
    return area;
}

Polygon rectangle(float left, float top, float right, float bottom)
{
    Polygon result;
    result.add({left, top});
    result.add({right, top});
    result.add({right, bottom});
    result.add({left, bottom});
    return result;
}

}  // namespace

int main()
{
    CHECK_NEAR(areaOf(rectangle(10.0F, 10.0F, 20.0F, 15.0F)), 50.0, 0.5);
    CHECK_NEAR(areaOf(rectangle(10.25F, 10.5F, 20.75F, 15.0F)), 47.25, 0.8);
    // Out of the picture on each side.
    CHECK_NEAR(areaOf(rectangle(-50.0F, -50.0F, 5.0F, 5.0F)), 25.0, 0.5);
    CHECK_NEAR(areaOf(rectangle(50.0F, 50.0F, 500.0F, 500.0F)), 100.0, 0.5);
    CHECK_NEAR(areaOf(rectangle(-500.0F, -500.0F, 500.0F, 500.0F)), 3600.0, 0.5);
    CHECK_NEAR(areaOf(rectangle(70.0F, 0.0F, 90.0F, 10.0F)), 0.0, 0.01);
    CHECK_NEAR(areaOf({}), 0.0, 0.01);

    Polygon circle;
    Polygon backwards;
    for (int corner = 0; corner < 8; ++corner) {
        const float angle = 6.2831853F * static_cast<float>(corner) / 8.0F;
        circle.add({30.0F + 10.0F * std::cos(angle), 30.0F + 10.0F * std::sin(angle)});
        backwards.add({30.0F + 10.0F * std::cos(angle), 30.0F - 10.0F * std::sin(angle)});
    }
    CHECK(circle.smooth().size() == Polygon::Capacity);
    CHECK_NEAR(areaOf(circle.smooth()), 314.2, 6.0);
    // The border goes out, whichever way the shape turns.
    CHECK_NEAR(areaOf(circle.smooth().grown(2.0F)), 452.4, 8.0);
    CHECK_NEAR(areaOf(backwards.smooth().grown(2.0F)), 452.4, 8.0);

    Polygon full;
    for (int index = 0; index < 200; ++index) {
        full.add({static_cast<float>(index % 7), static_cast<float>(index % 11)});
    }
    CHECK(full.size() == Polygon::Capacity);
    CHECK(full.smooth().size() == Polygon::Capacity);
    areaOf(full.grown(1.0F));
    return finish();
}
