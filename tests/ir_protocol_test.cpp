/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_remotes/ir_protocol.h>
#include <numeric>

namespace {

IrRawSignal encode(const char* protocol, std::uint32_t address, std::uint32_t command)
{
    IrRawSignal signal;
    CHECK(remotes::encodeMessage({protocol, address, command}, signal));
    for (std::size_t index = 0; index < signal.pulses.size(); ++index) {
        CHECK(signal.pulses[index].high == (index % 2 == 0));
    }
    return signal;
}

// Bits told by the length of the spaces, the lowest first.
std::uint32_t bitsOf(const IrRawSignal& signal, std::size_t first, std::size_t count, std::uint32_t limit)
{
    std::uint32_t bits = 0;
    for (std::size_t bit = 0; bit < count; ++bit) {
        bits |= (signal.pulses[3 + (first + bit) * 2].durationUs > limit ? 1U : 0U) << bit;
    }
    return bits;
}

void testKaseikyo()
{
    // Panasonic: vendor 0x2002, whose parity is 0.
    const auto signal = encode("Kaseikyo", 0x00200280, 0x3D);
    CHECK(signal.carrierFrequency == 38000);
    CHECK(signal.pulses.size() == 99);
    CHECK(signal.pulses[0].durationUs == 3456 && signal.pulses[1].durationUs == 1728);
    CHECK(bitsOf(signal, 0, 16, 800) == 0x2002);
    CHECK(bitsOf(signal, 16, 8, 800) == 0x80);
    CHECK(bitsOf(signal, 24, 8, 800) == 0xD0);
    CHECK(bitsOf(signal, 32, 8, 800) == 0x03);
    CHECK(bitsOf(signal, 40, 8, 800) == (0x80 ^ 0xD0 ^ 0x03));
}

void testPioneer()
{
    const auto signal = encode("Pioneer", 0xAA, 0x1C);
    CHECK(signal.carrierFrequency == 40000);
    CHECK(signal.pulses.size() == 135);
    CHECK(bitsOf(signal, 0, 32, 1000) == 0xE31C55AA);
    // Two equal frames with a pause.
    CHECK(signal.pulses[67].durationUs == 26500);
    for (std::size_t index = 0; index < 67; ++index) {
        CHECK(signal.pulses[index].durationUs == signal.pulses[68 + index].durationUs);
    }
}

void testRca()
{
    const auto signal = encode("RCA", 0xF, 0x54);
    CHECK(signal.pulses.size() == 51);
    CHECK(signal.pulses[0].durationUs == 4000 && signal.pulses[1].durationUs == 4000);
    CHECK(bitsOf(signal, 0, 24, 1500) == 0xAB054F);
}

void testRc5()
{
    // The second bit is 1 for RC5 and 0 for RC5X, for any command.
    const auto plain    = encode("RC5", 0, 0x0C);
    const auto extended = encode("RC5X", 0, 0x0C);
    CHECK(plain.pulses[0].durationUs == 889 && plain.pulses[1].durationUs == 889);
    CHECK(extended.pulses[0].durationUs == 1778);
    CHECK(encode("RC5X", 0, 0x4C).pulses[0].durationUs == 1778);
}

void testLimits()
{
    IrRawSignal signal;
    CHECK(!remotes::encodeMessage({"Kaseikyo", 1U << 26U, 0}, signal));
    CHECK(!remotes::encodeMessage({"RCA", 0x10, 0}, signal));
    CHECK(!remotes::encodeMessage({"Pioneer", 0, 0x100}, signal));
    CHECK(!remotes::encodeMessage({"Unknown", 0, 0}, signal));
    CHECK(!remotes::encodeMessage({"NEC42ext", 1U << 26U, 0}, signal));
    // 26 bits, then 16.
    const auto wide = encode("NEC42ext", 0x2000001, 0x8001);
    CHECK(wide.pulses.size() == 87);
    CHECK(bitsOf(wide, 0, 26, 1000) == 0x2000001 && bitsOf(wide, 26, 16, 1000) == 0x8001);
}

}  // namespace

int main()
{
    testKaseikyo();
    testPioneer();
    testRca();
    testRc5();
    testLimits();
    return finish();
}
