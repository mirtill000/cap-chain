/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace qr {

struct Codes {
    std::string wifiName;
    // Empty for an open network.
    std::string wifiPassword;
    std::string contactName;
    std::string contactPhone;
    std::string contactEmail;
    std::string link;

    bool operator==(const Codes& other) const
    {
        return wifiName == other.wifiName && wifiPassword == other.wifiPassword && contactName == other.contactName &&
               contactPhone == other.contactPhone && contactEmail == other.contactEmail && link == other.link;
    }
};

// Text of each code, empty when there is nothing to show.
std::string wifiText(const Codes& codes);
std::string contactText(const Codes& codes);
std::string linkText(const Codes& codes);

std::string save(const Codes& codes);
Codes load(const std::string& json);

// Page to fill in with a phone. Never contains the saved password.
std::string formPage(const Codes& codes);
// Applies a submitted form. False when a value cannot be used: nothing changes then.
bool applyForm(const std::string& body, Codes& codes, std::string& problem);
std::string answerPage(bool success, const std::string& problem);

// Smallest QR version that holds a text with the lowest error correction, 0 when none does.
int versionFor(std::size_t size);

}  // namespace qr
