/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "hal.h"

#include <cstddef>
#include <cstdint>

struct TrackerInfo {
    BleTracker tracker = BleTracker::None;
    TrackerOwner owner = TrackerOwner::Unknown;
};

// Looks for the announcement of a location tracker in the data of an advertising packet.
TrackerInfo recognizeTracker(const std::uint8_t* data, std::size_t size);
