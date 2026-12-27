/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <hal/service_question.h>
#include <string>
#include <vector>

// What the answers of the services say about them and about the device. No dependency on the hardware.
namespace lan_ports {

struct Service {
    // The program or the device, in a few words. Empty when it does not tell.
    std::string name;
    // Everything readable, one thing for each line.
    std::string details;
};

Service readService(const ServiceAnswer& answer);

struct Identity {
    // "Printer". Empty when nothing points to something.
    std::string kind;
    // Maker and model, when the device tells them.
    std::string model;
    // What the kind was guessed from.
    std::string reason;
};

// The first clue that is found, from the surest one. Anyone can write anything in an answer: it is only a guess.
Identity identify(const std::vector<std::uint16_t>& ports, const std::vector<ServiceAnswer>& answers, bool router);

}  // namespace lan_ports
