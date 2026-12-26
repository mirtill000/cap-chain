/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "hal.h"

#include <array>
#include <cstdint>

// Reports of the Bluetooth remote: a plain keyboard for the slides and media controls.

inline constexpr std::uint8_t KeyboardReport = 1;
inline constexpr std::uint8_t MediaReport    = 2;

inline constexpr std::uint8_t ReportMap[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop)
    0x09, 0x06,        // Usage (Keyboard)
    0xA1, 0x01,        // Collection (Application)
    0x85, 0x01,        //   Report ID (1)
    0x05, 0x07,        //   Usage Page (Keyboard)
    0x19, 0xE0,        //   Usage Minimum (Left Control)
    0x29, 0xE7,        //   Usage Maximum (Right GUI)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x08,        //   Report Count (8)
    0x81, 0x02,        //   Input (Data, Variable, Absolute)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x01,        //   Input (Constant)
    0x19, 0x00,        //   Usage Minimum (0)
    0x29, 0x65,        //   Usage Maximum (101)
    0x25, 0x65,        //   Logical Maximum (101)
    0x95, 0x06,        //   Report Count (6)
    0x81, 0x00,        //   Input (Data, Array, Absolute)
    0xC0,              // End Collection
    0x05, 0x0C,        // Usage Page (Consumer)
    0x09, 0x01,        // Usage (Consumer Control)
    0xA1, 0x01,        // Collection (Application)
    0x85, 0x02,        //   Report ID (2)
    0x19, 0x00,        //   Usage Minimum (0)
    0x2A, 0xFF, 0x03,  //   Usage Maximum (1023)
    0x15, 0x00,        //   Logical Minimum (0)
    0x26, 0xFF, 0x03,  //   Logical Maximum (1023)
    0x75, 0x10,        //   Report Size (16)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x00,        //   Input (Data, Array, Absolute)
    0xC0,              // End Collection
};

struct KeyUsage {
    std::uint8_t report = MediaReport;
    std::uint16_t usage = 0;
};

constexpr KeyUsage usageOf(BleKey key)
{
    switch (key) {
        case BleKey::PlayPause:
            return {MediaReport, 0xCD};
        case BleKey::NextTrack:
            return {MediaReport, 0xB5};
        case BleKey::PreviousTrack:
            return {MediaReport, 0xB6};
        case BleKey::VolumeUp:
            return {MediaReport, 0xE9};
        case BleKey::VolumeDown:
            return {MediaReport, 0xEA};
        case BleKey::Mute:
            return {MediaReport, 0xE2};
        case BleKey::RightArrow:
            return {KeyboardReport, 0x4F};
        case BleKey::LeftArrow:
            return {KeyboardReport, 0x50};
        default:
            return {KeyboardReport, 0x3E};
    }
}
