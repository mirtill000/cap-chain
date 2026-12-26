/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lan_devices {

using HardwareAddress = std::array<std::uint8_t, 6>;

// Devices already seen on the last networks. Only short codes of names and addresses are kept.
class KnownDevices {
public:
    static constexpr std::size_t MaximumNetworks = 4;
    static constexpr std::size_t MaximumDevices  = 48;

    // Damaged lines are left out.
    void load(std::string_view text);
    std::string save() const;

    // False until a search on this network was finished: then nothing is new.
    bool knowsNetwork(std::string_view name) const;
    bool isNew(std::string_view network, const HardwareAddress& device) const;
    // Adds the result of a finished search. The oldest networks and devices are forgotten.
    void learn(std::string_view network, const std::vector<HardwareAddress>& devices);

private:
    struct Network {
        std::uint32_t code = 0;
        std::vector<std::uint32_t> devices;
    };

    const Network* find(std::string_view name) const;

    // The last one is the newest, for the devices too.
    std::vector<Network> _networks;
};

}  // namespace lan_devices
