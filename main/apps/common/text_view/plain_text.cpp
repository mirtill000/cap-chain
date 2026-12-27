/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "plain_text.h"

#include <cstdint>

namespace {

// The next character, or 0 when it is damaged. Always moves on.
std::uint32_t takeCharacter(std::string_view& text)
{
    const auto first = static_cast<unsigned char>(text[0]);
    text.remove_prefix(1);
    if (first < 0x80) {
        return first;
    }
    const int more = first >= 0xF0 ? 3 : (first >= 0xE0 ? 2 : (first >= 0xC0 ? 1 : 0));
    if (more == 0) {
        return 0;
    }
    std::uint32_t value = first & (0x3FU >> static_cast<unsigned>(more));
    for (int index = 0; index < more; ++index) {
        if (text.empty() || (static_cast<unsigned char>(text[0]) & 0xC0U) != 0x80U) {
            return 0;
        }
        value = value << 6U | (static_cast<unsigned char>(text[0]) & 0x3FU);
        text.remove_prefix(1);
    }
    return value;
}

const char* simpleForm(std::uint32_t character)
{
    switch (character) {
        case 0x00A0:
        case 0x2009:
        case 0x202F:
            return " ";
        case 0x2010:
        case 0x2011:
        case 0x2012:
        case 0x2013:
        case 0x2014:
        case 0x2212:
        case 0x2022:
            return "-";
        case 0x2018:
        case 0x2019:
        case 0x2032:
            return "'";
        case 0x201C:
        case 0x201D:
        case 0x201E:
        case 0x2033:
            return "\"";
        case 0x2026:
            return "...";
        case 0x20AC:
            return "\xE2\x82\xAC";
        default:
            return "";
    }
}

}  // namespace

namespace common {

std::string plainText(std::string_view text, bool lines)
{
    std::string result;
    while (!text.empty()) {
        const std::string_view before = text;
        const std::uint32_t character = takeCharacter(text);
        if (character == '\n' && lines) {
            result += '\n';
        } else if (character == '\n' || character == '\t') {
            result += ' ';
        } else if ((character >= 0x20 && character < 0x7F) || (character > 0xA0 && character <= 0xFF)) {
            result += before.substr(0, before.size() - text.size());
        } else {
            result += simpleForm(character);
        }
    }
    return result;
}

std::string shortened(std::string text, std::size_t size)
{
    if (text.size() > size) {
        while (size > 0 && (static_cast<unsigned char>(text[size]) & 0xC0U) == 0x80U) {
            --size;
        }
        text.resize(size);
    }
    return text;
}

std::string_view trimmed(std::string_view text)
{
    constexpr std::string_view Blank = " \t\r\n";
    const auto first                 = text.find_first_not_of(Blank);
    return first == std::string_view::npos ? std::string_view()
                                           : text.substr(first, text.find_last_not_of(Blank) - first + 1);
}

std::string foldedText(std::string_view text)
{
    // U+00C0 to U+00FF, already small.
    constexpr std::string_view Latin = "aaaaaaaceeeeiiiidnooooo ouuuuytsaaaaaaaceeeeiiiidnooooo ouuuuyty";
    std::string result;
    while (!text.empty()) {
        const std::uint32_t character = takeCharacter(text);
        if (character >= 0xC0 && character <= 0xFF) {
            result += Latin[character - 0xC0];
        } else if (character >= 'A' && character <= 'Z') {
            result += static_cast<char>(character + 0x20);
        } else if (character >= 0x20 && character < 0x7F) {
            result += static_cast<char>(character);
        }
    }
    return result;
}

}  // namespace common
