/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "channel_data.h"

#include <algorithm>
#include <cstdlib>

namespace {

constexpr float WeakRssi  = -95.0F;
constexpr float RssiRange = 60.0F;
// Channels are 5 MHz apart, a network takes 20 MHz.
constexpr int Overlap = 4;

}  // namespace

namespace wifi_channels {

Channels measure(const std::vector<WifiNetwork>& networks)
{
    Channels channels{};
    for (const auto& network : networks) {
        if (network.channel < 1 || network.channel > ChannelCount) {
            continue;
        }
        auto& own     = channels[static_cast<std::size_t>(network.channel - 1)];
        own.strongest = own.networks == 0 ? network.rssi : std::max(own.strongest, network.rssi);
        ++own.networks;
        const float power = std::clamp((static_cast<float>(network.rssi) - WeakRssi) / RssiRange, 0.05F, 1.0F);
        for (int channel = 1; channel <= ChannelCount; ++channel) {
            const int distance = std::abs(channel - network.channel);
            if (distance <= Overlap) {
                channels[static_cast<std::size_t>(channel - 1)].load +=
                    power * (1.0F - static_cast<float>(distance) / static_cast<float>(Overlap + 1));
            }
        }
    }
    return channels;
}

int quietest(const Channels& channels)
{
    int best = 1;
    for (const int channel : {6, 11}) {
        if (channels[static_cast<std::size_t>(channel - 1)].load < channels[static_cast<std::size_t>(best - 1)].load) {
            best = channel;
        }
    }
    return best;
}

}  // namespace wifi_channels
