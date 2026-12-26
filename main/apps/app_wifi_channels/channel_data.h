/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <hal/hal.h>
#include <vector>

namespace wifi_channels {

inline constexpr int ChannelCount = 13;

struct Channel {
    // Networks received on this channel and power of the strongest one.
    int networks  = 0;
    int strongest = 0;
    // Grows with the number and the power of the networks that overlap the channel.
    float load = 0.0F;
};

using Channels = std::array<Channel, ChannelCount>;

Channels measure(const std::vector<WifiNetwork>& networks);
// The least used of 1, 6 and 11, the only three that do not overlap.
int quietest(const Channels& channels);

}  // namespace wifi_channels
