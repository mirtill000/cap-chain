/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <string>

// How to ask a service what it is.
enum class ServiceQuestion : std::uint8_t {
    None,
    // Only waits for what the service says first.
    Listen,
    // Asks for the first page.
    Web,
    SecureWeb,
    // Asks a camera which requests it knows.
    Rtsp,
    // Asks with UDP for the description of the device and reads it, when it is on the same device.
    Upnp,
};

struct ServiceRequest {
    std::uint16_t port       = 0;
    ServiceQuestion question = ServiceQuestion::None;
};

struct ServiceAnswer {
    std::uint16_t port       = 0;
    ServiceQuestion question = ServiceQuestion::None;
    // As it arrived, any byte is possible. Empty when it kept silent.
    std::string text;
    // Subject of the certificate, not verified.
    std::string certificate;
};
