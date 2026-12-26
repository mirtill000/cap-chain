/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "image.h"

#include "image_reader.h"

#include <array>

namespace gfx {

void drawImage(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y)
{
    std::array<std::uint16_t, 240> row;
    if (image.width > row.size()) {
        return;
    }
    ImageReader reader(image);
    for (int line = 0; line < image.height && reader.read(row.data(), image.width); ++line) {
        canvas.pushImage(x, y + line, image.width, 1, reinterpret_cast<const lgfx::swap565_t*>(row.data()));
    }
}

}  // namespace gfx
