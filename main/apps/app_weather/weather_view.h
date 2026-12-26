/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "weather_data.h"

#include <apps/common/list_view/list_view.h>
#include <optional>
#include <string>

namespace weather {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xCFEBFF,
    .surface    = 0xF6FBFF,
    .text       = 0x24577F,
    .secondary  = 0x5F8DB0,
    .accent     = 0x74B8E8,
    .track      = 0xBFDFF5,
};

struct Content {
    std::string place;
    // Under the name of the place.
    std::string status;
    std::optional<Forecast> forecast;
    // Used without a forecast.
    std::string message;
    std::string hint;
};

void draw(const Content& content);
// A picture with this width around a point.
void drawSky(lgfx::LGFX_Sprite& canvas, int x, int y, int size, std::uint32_t background, Sky sky, bool night);

}  // namespace weather
