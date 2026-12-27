/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <string>
#include <string_view>

namespace common {

std::string htmlText(std::string_view text);

// Value of a field of a form sent as application/x-www-form-urlencoded, decoded. False when it is missing.
bool findFormField(std::string_view body, std::string_view name, std::string& value);

// File of a form sent as multipart/form-data. The views refer to the body.
struct UploadedFile {
    std::string_view name;
    std::string_view content;
};

bool findUploadedFile(std::string_view content_type, std::string_view body, UploadedFile& file);

}  // namespace common
