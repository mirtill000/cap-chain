/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ir_protocol.h"

#include <algorithm>
#include <cstddef>

namespace {

using remotes::IrMessage;

constexpr std::uint32_t NecCarrier     = 38000;
constexpr std::uint32_t RcCarrier      = 36000;
constexpr std::uint32_t SonyCarrier    = 40000;
constexpr std::uint32_t PioneerCarrier = 40000;
constexpr std::uint32_t PioneerPauseUs = 26000;
constexpr std::uint32_t KaseikyoUnit   = 432;
constexpr std::size_t FramePulses      = 67;

// Builds a signal from marks and spaces of any length.
class Builder {
public:
    Builder(IrRawSignal& signal, std::uint32_t carrier) : _signal(signal)
    {
        signal                  = {};
        signal.carrierFrequency = carrier;
    }

    void add(bool high, std::uint32_t duration)
    {
        if (!_signal.pulses.empty() && _signal.pulses.back().high == high) {
            _signal.pulses.back().durationUs += duration;
        } else if (high || !_signal.pulses.empty()) {
            _signal.pulses.push_back({high, duration});
        }
    }

    // The space after the last mark is not sent.
    void finish()
    {
        if (!_signal.pulses.empty() && !_signal.pulses.back().high) {
            _signal.pulses.pop_back();
        }
    }

private:
    IrRawSignal& _signal;
};

// Least significant bit first, the length of the space tells the value.
void addDistanceBits(Builder& builder, std::uint32_t bits, int count, std::uint32_t mark, std::uint32_t zero,
                     std::uint32_t one)
{
    for (int bit = 0; bit < count; ++bit) {
        builder.add(true, mark);
        builder.add(false, (bits >> bit & 1U) != 0 ? one : zero);
    }
}

void addNec(IrRawSignal& signal, std::uint32_t first, int first_count, std::uint32_t second, int second_count)
{
    Builder builder(signal, NecCarrier);
    builder.add(true, 9000);
    builder.add(false, 4500);
    addDistanceBits(builder, first, first_count, 560, 560, 1690);
    addDistanceBits(builder, second, second_count, 560, 560, 1690);
    builder.add(true, 560);
}

void addSony(IrRawSignal& signal, std::uint32_t bits, int count)
{
    Builder builder(signal, SonyCarrier);
    builder.add(true, 2400);
    builder.add(false, 600);
    for (int bit = 0; bit < count; ++bit) {
        builder.add(true, (bits >> bit & 1U) != 0 ? 1200 : 600);
        builder.add(false, 600);
    }
    builder.finish();
}

// Most significant bit first, two halves of opposite level for each bit.
void addPhaseBits(Builder& builder, std::uint32_t bits, int count, std::uint32_t half, bool one_starts_high)
{
    for (int bit = count - 1; bit >= 0; --bit) {
        const bool starts_high = ((bits >> bit & 1U) != 0) == one_starts_high;
        builder.add(starts_high, half);
        builder.add(!starts_high, half);
    }
}

std::uint32_t withInverse(std::uint32_t value, int count)
{
    const std::uint32_t mask = (1U << count) - 1U;
    return (value & mask) | (~value & mask) << count;
}

bool near(const IrRawPulse& pulse, std::uint32_t expected)
{
    return pulse.durationUs >= expected * 3 / 4 && pulse.durationUs <= expected * 5 / 4;
}

}  // namespace

namespace remotes {

bool encodeMessage(const IrMessage& message, IrRawSignal& signal)
{
    const auto fits = [&message](int address_bits, int command_bits) {
        return message.address >> address_bits == 0 && message.command >> command_bits == 0;
    };
    const std::uint32_t address     = message.address;
    const std::uint32_t command     = message.command;
    const std::string_view protocol = message.protocol;
    if (protocol == "NEC" && fits(8, 8)) {
        addNec(signal, withInverse(address, 8), 16, withInverse(command, 8), 16);
        return true;
    }
    if (protocol == "NECext" && fits(16, 16)) {
        addNec(signal, address, 16, command, 16);
        return true;
    }
    if (protocol == "NEC42" && fits(13, 8)) {
        addNec(signal, withInverse(address, 13), 26, withInverse(command, 8), 16);
        return true;
    }
    if (protocol == "Samsung32" && fits(8, 8)) {
        Builder builder(signal, NecCarrier);
        builder.add(true, 4500);
        builder.add(false, 4500);
        addDistanceBits(builder, address | address << 8U, 16, 550, 550, 1650);
        addDistanceBits(builder, withInverse(command, 8), 16, 550, 550, 1650);
        builder.add(true, 550);
        return true;
    }
    if ((protocol == "SIRC" && fits(5, 7)) || (protocol == "SIRC15" && fits(8, 7)) ||
        (protocol == "SIRC20" && fits(13, 7))) {
        addSony(signal, command | address << 7U, protocol == "SIRC" ? 12 : (protocol == "SIRC15" ? 15 : 20));
        return true;
    }
    if ((protocol == "RC5" && fits(5, 6)) || (protocol == "RC5X" && fits(5, 7))) {
        // The second bit replaces the seventh bit of the command, inverted. The third changes at each press.
        const std::uint32_t start = protocol == "RC5X" ? 0b100U : 0b110U;
        Builder builder(signal, RcCarrier);
        addPhaseBits(builder, start << 11U | address << 6U | (command & 0x3FU), 14, 889, false);
        builder.finish();
        return true;
    }
    if (protocol == "Kaseikyo" && fits(26, 10)) {
        // Vendor, its parity, two genres, command, identifier, then the parity of the last three bytes.
        const std::uint32_t vendor = address >> 8U & 0xFFFFU;
        std::uint32_t parity       = (vendor ^ vendor >> 8U) & 0xFFU;
        parity                     = (parity ^ parity >> 4U) & 0xFU;
        const std::uint32_t first  = parity | (address & 0xF0U);
        const std::uint32_t second = (address & 0xFU) | (command & 0xFU) << 4U;
        const std::uint32_t third  = command >> 4U | address >> 24U << 6U;
        Builder builder(signal, NecCarrier);
        builder.add(true, KaseikyoUnit * 8);
        builder.add(false, KaseikyoUnit * 4);
        addDistanceBits(builder, vendor | first << 16U | second << 24U, 32, KaseikyoUnit, KaseikyoUnit,
                        KaseikyoUnit * 3);
        addDistanceBits(builder, third | (first ^ second ^ third) << 8U, 16, KaseikyoUnit, KaseikyoUnit,
                        KaseikyoUnit * 3);
        builder.add(true, KaseikyoUnit);
        return true;
    }
    if (protocol == "Pioneer" && fits(8, 8)) {
        Builder builder(signal, PioneerCarrier);
        // Sent twice, or devices ignore it.
        for (int frame = 0; frame < 2; ++frame) {
            builder.add(false, PioneerPauseUs);
            builder.add(true, 8500);
            builder.add(false, 4225);
            addDistanceBits(builder, withInverse(address, 8) | withInverse(command, 8) << 16U, 32, 500, 500, 1500);
            // One more bit, always zero.
            builder.add(true, 500);
            builder.add(false, 500);
        }
        builder.finish();
        return true;
    }
    if (protocol == "RCA" && fits(4, 8)) {
        const std::uint32_t value = address | command << 4U;
        Builder builder(signal, NecCarrier);
        builder.add(true, 4000);
        builder.add(false, 4000);
        addDistanceBits(builder, withInverse(value, 12), 24, 500, 1000, 2000);
        builder.add(true, 500);
        return true;
    }
    if (protocol == "RC6" && fits(8, 8)) {
        Builder builder(signal, RcCarrier);
        builder.add(true, 2666);
        builder.add(false, 889);
        // Start and mode 0, then the wide bit that changes at each press.
        addPhaseBits(builder, 0b1000U, 4, 444, true);
        addPhaseBits(builder, 0, 1, 889, true);
        addPhaseBits(builder, address << 8U | command, 16, 444, true);
        builder.finish();
        return true;
    }
    return false;
}

bool decodeMessage(const IrRawSignal& signal, IrMessage& message)
{
    const auto& pulses = signal.pulses;
    if (pulses.size() != FramePulses || signal.carrierFrequency < 36000 || signal.carrierFrequency > 40000) {
        return false;
    }
    for (std::size_t index = 0; index < pulses.size(); ++index) {
        if (pulses[index].high != (index % 2 == 0)) {
            return false;
        }
    }
    const bool nec = near(pulses[0], 9000);
    if ((!nec && !near(pulses[0], 4500)) || !near(pulses[1], 4500) || !near(pulses.back(), 560)) {
        return false;
    }
    std::uint32_t bits = 0;
    for (std::size_t bit = 0; bit < 32; ++bit) {
        const auto& space = pulses[3 + bit * 2];
        const bool one    = near(space, 1690);
        if (!near(pulses[2 + bit * 2], 560) || (!one && !near(space, 560))) {
            return false;
        }
        bits |= (one ? 1U : 0U) << bit;
    }

    const std::uint32_t address = bits & 0xFFFFU;
    const std::uint32_t command = bits >> 16U;
    const bool command_checks   = command == withInverse(command & 0xFFU, 8);
    if (!nec) {
        message = {"Samsung32", address & 0xFFU, command & 0xFFU};
        return command_checks && (address & 0xFFU) == address >> 8U;
    }
    if (command_checks && address == withInverse(address & 0xFFU, 8)) {
        message = {"NEC", address & 0xFFU, command & 0xFFU};
    } else {
        message = {"NECext", address, command};
    }
    return true;
}

}  // namespace remotes
