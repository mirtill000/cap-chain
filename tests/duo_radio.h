/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/link/link_session.h>
#include <cstdint>
#include <deque>
#include <random>

// Two sessions with a radio between them that is late and loses packets.
struct Radio {
    struct Flying {
        std::uint32_t at;
        int to;
        duo::Packet packet;
    };

    std::mt19937 chance{5};
    int loss = 0;
    // Each packet takes from the first to the second number of milliseconds, so that they also arrive in another order.
    std::uint32_t quickest = 1;
    std::uint32_t slowest  = 1;
    bool cut               = false;
    std::uint32_t now      = 0xFFFFF000U;
    duo::Session sessions[2];
    std::deque<Flying> flying;
    int sent = 0;

    static duo::Address address(int side)
    {
        return {2, 0, 0, 0, 0, static_cast<std::uint8_t>(side + 1)};
    }
    void start(int side, bool known, std::uint32_t nonce, duo::GameId game = duo::GameId::Duel)
    {
        duo::Self self;
        self.address = address(side);
        self.device  = side == 0 ? duo::Device::Captain : duo::Device::StopWatch;
        self.motor   = side == 1;
        self.nonce   = nonce;
        sessions[side].start(game, self,
                             known ? std::vector<duo::Address>{address(1 - side)} : std::vector<duo::Address>{}, now);
    }
    void put(int from, const duo::Packet& packet)
    {
        ++sent;
        if (!cut && static_cast<int>(chance() % 100U) >= loss) {
            flying.push_back(
                {now + quickest + static_cast<std::uint32_t>(chance() % (slowest - quickest + 1U)), 1 - from, packet});
        }
    }
    void step(std::uint32_t milliseconds = 1)
    {
        for (std::uint32_t passed = 0; passed < milliseconds; ++passed) {
            ++now;
            for (std::size_t index = 0; index < flying.size();) {
                if (static_cast<std::int32_t>(now - flying[index].at) < 0) {
                    ++index;
                    continue;
                }
                const auto arrived = flying[index];
                flying.erase(flying.begin() + static_cast<std::ptrdiff_t>(index));
                sessions[arrived.to].receive(address(1 - arrived.to), arrived.packet.data.data(), arrived.packet.size,
                                             now);
            }
            for (int side = 0; side < 2; ++side) {
                duo::Packet packet;
                while (sessions[side].next(packet, now)) {
                    put(side, packet);
                }
            }
        }
    }
    bool ready() const
    {
        return sessions[0].state() == duo::Session::State::Ready && sessions[1].state() == duo::Session::State::Ready;
    }
};
