/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_ir_analyzer/ir_analysis.h>
#include <apps/app_remotes/clean_signal.h>
#include <random>

using remotes::IrMessage;

namespace {

struct Protocol {
    const char* name;
    int addressBits;
    int commandBits;
};

constexpr Protocol Protocols[] = {
    {"NEC", 8, 8},     {"NECext", 16, 16}, {"NEC42", 13, 8}, {"Samsung32", 8, 8},  {"SIRC", 5, 7},
    {"SIRC15", 8, 7},  {"SIRC20", 13, 7},  {"RC5", 5, 6},    {"RC5X", 5, 7},       {"Kaseikyo", 26, 10},
    {"Pioneer", 8, 8}, {"RCA", 4, 8},      {"RC6", 8, 8},    {"NEC42ext", 26, 16},
};

std::mt19937 generator(7);

std::uint32_t bits(int count)
{
    return static_cast<std::uint32_t>(generator() & ((1ULL << count) - 1ULL));
}

// As it comes out of a receiver: every length a little wrong, with marks and spaces off by the same amount.
IrRawSignal received(IrRawSignal signal, int bias, int noise)
{
    for (auto& pulse : signal.pulses) {
        const int error  = (pulse.high ? bias : -bias) + static_cast<int>(generator() % (2U * noise + 1U)) - noise;
        pulse.durationUs = static_cast<std::uint32_t>(static_cast<int>(pulse.durationUs) + error);
    }
    return signal;
}

IrRawSignal scaled(IrRawSignal signal, std::uint32_t percent)
{
    for (auto& pulse : signal.pulses) {
        pulse.durationUs = pulse.durationUs * percent / 100;
    }
    return signal;
}

void checkMessage(const IrRawSignal& signal, const IrMessage& sent)
{
    const auto analysis = ir_analyzer::analyze(signal);
    CHECK(analysis.message.has_value());
    if (!analysis.message) {
        std::printf("  %s %x %x\n", sent.protocol.c_str(), sent.address, sent.command);
        return;
    }
    const auto& found = *analysis.message;
    // Names of the same message: the wider NEC also covers the plain one.
    const bool same = found.protocol == sent.protocol && found.address == sent.address && found.command == sent.command;
    IrRawSignal again;
    IrRawSignal first;
    CHECK(remotes::encodeMessage(found, again) && remotes::encodeMessage(sent, first));
    bool equal = again.pulses.size() == first.pulses.size();
    for (std::size_t index = 0; equal && index < again.pulses.size(); ++index) {
        equal = again.pulses[index].durationUs == first.pulses[index].durationUs;
    }
    CHECK(same || equal);
    if (!same && !equal && failures < 10) {
        std::printf("  %s %x %x read as %s %x %x\n", sent.protocol.c_str(), sent.address, sent.command,
                    found.protocol.c_str(), found.address, found.command);
    }
}

void testEveryProtocol()
{
    for (const auto& protocol : Protocols) {
        for (int round = 0; round < 1000; ++round) {
            IrMessage message{protocol.name, bits(protocol.addressBits), bits(protocol.commandBits)};
            if (message.protocol == "RC5X") {
                message.command |= 0x40U;
            }
            IrRawSignal signal;
            CHECK(remotes::encodeMessage(message, signal));
            checkMessage(signal, message);
            checkMessage(received(signal, 40, 30), message);
            checkMessage(received(signal, -40, 30), message);
            checkMessage(scaled(signal, 103), message);
            checkMessage(scaled(signal, 97), message);
            // Only the speed tells NEC and Pioneer apart, and they differ by a tenth.
            const bool alike = message.protocol == "NEC" || message.protocol == "Pioneer";
            if (!alike) {
                checkMessage(scaled(signal, 110), message);
                checkMessage(scaled(signal, 91), message);
            }
        }
    }
}

void testRepeatedPress()
{
    // The bit that changes at each press of RC5: the third one, sent inverted here.
    IrRawSignal signal;
    CHECK(remotes::encodeMessage({"RC5", 0x00, 0x0C}, signal));
    const auto first = ir_analyzer::analyze(signal);
    CHECK(first.message && first.message->command == 0x0C);

    // 1 1 1 00000 001100 in halves, without the first low one.
    const char levels[] =
        "1"
        "01"
        "01"
        "10"
        "10"
        "10"
        "10"
        "10"
        "10"
        "10"
        "01"
        "01"
        "10"
        "10";
    IrRawSignal other;
    for (const char* level = levels; *level != '\0'; ++level) {
        const bool high = *level == '1';
        if (!other.pulses.empty() && other.pulses.back().high == high) {
            other.pulses.back().durationUs += 889;
        } else {
            other.pulses.push_back({high, 889});
        }
    }
    const auto second = ir_analyzer::analyze(other);
    CHECK(second.message && second.message->protocol == "RC5" && second.message->address == 0 &&
          second.message->command == 0x0C);
}

void testParts()
{
    IrRawSignal signal;
    CHECK(remotes::encodeMessage({"NEC", 0x04, 0x08}, signal));
    auto twice = signal;
    twice.pulses.push_back({false, 40000});
    twice.pulses.insert(twice.pulses.end(), signal.pulses.begin(), signal.pulses.end());
    const auto analysis = ir_analyzer::analyze(twice);
    CHECK(analysis.frames == 2 && analysis.message && analysis.message->protocol == "NEC");
    CHECK(analysis.leadMark == 9000 && analysis.leadSpace == 4500);

    const auto one = ir_analyzer::analyze(signal);
    CHECK(one.frames == 1 && one.marks.size() == 1 && one.marks[0] == 560);
    CHECK(one.spaces.size() == 2 && one.spaces[0] == 560 && one.spaces[1] == 1690);

    IrRawSignal repeat;
    repeat.pulses = {{true, 9050}, {false, 2230}, {true, 590}};
    CHECK(ir_analyzer::analyze(repeat).repeat && !ir_analyzer::analyze(repeat).message);
    CHECK(!one.repeat);
}

void testOthers()
{
    CHECK(!ir_analyzer::analyze({}).message);
    int recognized = 0;
    for (int round = 0; round < 100000; ++round) {
        IrRawSignal signal;
        const std::size_t count = 1 + generator() % 140U;
        for (std::size_t index = 0; index < count; ++index) {
            signal.pulses.push_back({index % 2 == 0, static_cast<std::uint32_t>(100U + generator() % 5000U)});
        }
        recognized += ir_analyzer::analyze(signal).message ? 1 : 0;
    }
    CHECK(recognized == 0);

    // One bit of the check of NEC changed: it is still the wider kind, never the plain one with a wrong value.
    IrRawSignal signal;
    CHECK(remotes::encodeMessage({"Samsung32", 0x07, 0x02}, signal));
    signal.pulses[3 + 30 * 2].durationUs = signal.pulses[3 + 30 * 2].durationUs > 1000 ? 550 : 1650;
    CHECK(!ir_analyzer::analyze(signal).message);
}

bool sameLengths(const IrRawSignal& one, const IrRawSignal& other)
{
    bool same = one.pulses.size() == other.pulses.size() && one.carrierFrequency == other.carrierFrequency;
    for (std::size_t index = 0; same && index < one.pulses.size(); ++index) {
        same = one.pulses[index].high == other.pulses[index].high &&
               one.pulses[index].durationUs == other.pulses[index].durationUs;
    }
    return same;
}

void testCleanSignal()
{
    // What comes out of the receiver leaves again as the original remote sends it, with its carrier.
    for (const auto& protocol : Protocols) {
        for (int round = 0; round < 200; ++round) {
            IrMessage message{protocol.name, bits(protocol.addressBits), bits(protocol.commandBits)};
            if (message.protocol == "RC5X") {
                message.command |= 0x40U;
            }
            IrRawSignal sent;
            CHECK(remotes::encodeMessage(message, sent));
            auto copied             = received(sent, 40, 30);
            copied.carrierFrequency = 38000;
            if (message.protocol == "Pioneer") {
                // The capture ends at the pause between the two.
                copied.pulses.resize(67);
            }
            CHECK(sameLengths(remotes::cleanSignal(copied, false), sent));
            // The two kinds of press are read as the same message.
            IrRawSignal other;
            CHECK(remotes::encodeMessage(message, other, true));
            const bool changes = message.protocol.rfind("RC", 0) == 0 && message.protocol != "RCA";
            CHECK(sameLengths(sent, other) == !changes);
            CHECK(sameLengths(remotes::cleanSignal(received(other, 40, 30), false), sent));
        }
    }
    // Something else after a known message must not be lost, and an unknown signal does not change.
    IrRawSignal signal;
    CHECK(remotes::encodeMessage({"NEC", 0x04, 0x08}, signal));
    CHECK(remotes::onlyMessage(signal).has_value());
    signal.pulses.push_back({false, 40000});
    signal.pulses.push_back({true, 9000});
    signal.pulses.push_back({false, 2250});
    signal.pulses.push_back({true, 560});
    CHECK(!remotes::onlyMessage(signal) && sameLengths(remotes::cleanSignal(signal, false), signal));
    IrRawSignal unknown;
    unknown.carrierFrequency = 33000;
    unknown.pulses           = {{true, 1000}, {false, 700}, {true, 300}, {false, 4000}, {true, 900}};
    CHECK(sameLengths(remotes::cleanSignal(unknown, true), unknown));
    CHECK(remotes::cleanSignal({}, true).pulses.empty());
}

}  // namespace

int main()
{
    testCleanSignal();
    testEveryProtocol();
    testRepeatedPress();
    testParts();
    testOthers();
    return finish();
}
