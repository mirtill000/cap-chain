/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

// UTF-8 text from outside. No dependency on the display.
namespace common {

// Only characters that font_noto_sans_semibold_18 has: ASCII, Latin letters with accents and the euro. Quotes and
// dashes become the simple ones, the others, such as emoji, are left out. New lines are kept when asked.
std::string plainText(std::string_view text, bool lines);
// At most this many bytes, without cutting a character.
std::string shortened(std::string text, std::size_t size);
// Without the spaces at both ends.
std::string_view trimmed(std::string_view text);
// To compare words: small letters, without accents.
std::string foldedText(std::string_view text);

}  // namespace common
