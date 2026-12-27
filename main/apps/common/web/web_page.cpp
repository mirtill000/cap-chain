/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "web_page.h"

#include <algorithm>

namespace {

int hexValue(char digit)
{
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }
    digit = static_cast<char>(digit | 0x20);
    return digit >= 'a' && digit <= 'f' ? digit - 'a' + 10 : -1;
}

}  // namespace

namespace common {

std::string htmlText(std::string_view text)
{
    std::string result;
    for (const char character : text) {
        switch (character) {
            case '&':
                result += "&amp;";
                break;
            case '<':
                result += "&lt;";
                break;
            case '>':
                result += "&gt;";
                break;
            case '"':
                result += "&quot;";
                break;
            default:
                result += character;
                break;
        }
    }
    return result;
}

bool findFormField(std::string_view body, std::string_view name, std::string& value)
{
    while (!body.empty()) {
        const std::string_view pair = body.substr(0, body.find('&'));
        body.remove_prefix(std::min(pair.size() + 1, body.size()));
        if (pair.size() <= name.size() || pair.substr(0, name.size()) != name || pair[name.size()] != '=') {
            continue;
        }
        const std::string_view text = pair.substr(name.size() + 1);
        value.clear();
        for (std::size_t index = 0; index < text.size(); ++index) {
            if (text[index] == '%' && index + 2 < text.size() && hexValue(text[index + 1]) >= 0 &&
                hexValue(text[index + 2]) >= 0) {
                value += static_cast<char>(hexValue(text[index + 1]) * 16 + hexValue(text[index + 2]));
                index += 2;
            } else {
                value += text[index] == '+' ? ' ' : text[index];
            }
        }
        return true;
    }
    return false;
}

bool findUploadedFile(std::string_view content_type, std::string_view body, UploadedFile& file)
{
    constexpr std::string_view Key      = "boundary=";
    constexpr std::string_view NameKey  = "filename=\"";
    constexpr std::string_view BlankEnd = "\r\n\r\n";
    const std::size_t key               = content_type.find(Key);
    if (content_type.substr(0, 19) != "multipart/form-data" || key == std::string_view::npos) {
        return false;
    }
    std::string_view boundary = content_type.substr(key + Key.size());
    boundary                  = boundary.substr(0, boundary.find(';'));
    if (boundary.size() >= 2 && boundary.front() == '"' && boundary.back() == '"') {
        boundary = boundary.substr(1, boundary.size() - 2);
    }
    if (boundary.empty() || boundary.size() > 70) {
        return false;
    }
    const std::string delimiter = "--" + std::string(boundary);

    std::size_t part = body.find(delimiter);
    while (part != std::string_view::npos) {
        const std::size_t start = part + delimiter.size();
        const std::size_t next  = body.find("\r\n" + delimiter, start);
        if (next == std::string_view::npos) {
            return false;
        }
        const std::string_view text = body.substr(start, next - start);
        const std::size_t blank     = text.find(BlankEnd);
        const std::size_t name      = text.substr(0, blank).find(NameKey);
        if (blank != std::string_view::npos && name != std::string_view::npos) {
            const std::size_t first = name + NameKey.size();
            const std::size_t last  = text.find('"', first);
            if (last == std::string_view::npos || last > blank) {
                return false;
            }
            file.name    = text.substr(first, last - first);
            file.content = text.substr(blank + BlankEnd.size());
            return !file.content.empty();
        }
        part = next + 2;
    }
    return false;
}

}  // namespace common
