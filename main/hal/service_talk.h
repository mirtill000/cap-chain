/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "service_question.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

// Short conversations with the services of a device, to know what they are. Plain sockets and Mbed TLS, so that the
// tests run them on a computer. Nothing is ever tried: no passwords, no commands, no requests out of the ordinary.
namespace service_talk {

inline constexpr std::size_t MaximumText = 4096;

// The address is in host order.
ServiceAnswer ask(std::uint32_t address, const ServiceRequest& request, const std::atomic<bool>& cancelled);

// Port and path of the LOCATION header, only when it is http on the given address.
bool parseLocation(const std::string& answer, const std::string& address, std::uint16_t& port, std::string& path);

}  // namespace service_talk
