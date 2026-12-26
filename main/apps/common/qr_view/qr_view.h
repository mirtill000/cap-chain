/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <string>

namespace view {

// Smallest QR version that holds the bytes and can still be read on the display, 0 when there is none.
int qrVersion(std::size_t size);
// A code with its title and a hint, or only the two texts when there is nothing to encode.
void drawQrPage(const ListTheme& theme, const std::string& text, const std::string& title, const std::string& hint);

}  // namespace view
