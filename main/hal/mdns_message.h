/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The part of multicast DNS that asks devices for their names.
namespace mdns {

struct Description {
    std::string name;
    // What the device offers, as short text.
    std::string kind;
    // A better name replaces a worse one. 0 without a name.
    int rank = 0;
};

// Asks for the services that usually carry a readable name.
std::vector<std::uint8_t> serviceQuery();
// Asks for the name of one IPv4 address.
std::vector<std::uint8_t> addressQuery(const std::uint8_t (&address)[4]);

// Reads one answer. False when the packet is damaged or is not an answer.
bool readAnswer(const std::uint8_t* data, std::size_t size, Description& description);
// Keeps the best of two descriptions of the same device.
void merge(Description& description, const Description& other);

}  // namespace mdns
