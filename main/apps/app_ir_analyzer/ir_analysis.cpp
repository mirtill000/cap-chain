/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ir_analysis.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>

namespace {

using remotes::IrMessage;
using Pulses = std::vector<IrRawPulse>;

// Longer spaces separate two messages.
constexpr std::uint32_t PauseUs     = 6000;
constexpr std::size_t MaximumGroups = 3;

// Receivers make marks longer and spaces shorter, or the opposite, by some tens of microseconds.
bool near(std::uint32_t value, std::uint32_t expected)
{
    const std::uint32_t margin = std::max<std::uint32_t>(expected / 5, 130);
    return value + margin >= expected && value <= expected + margin;
}

// The message sent again has to give what was received. Tells how far it is, or nothing when it is another signal.
std::optional<std::uint64_t> distance(const IrMessage& message, const Pulses& frame)
{
    IrRawSignal signal;
    if (!remotes::encodeMessage(message, signal) || signal.pulses.size() < frame.size()) {
        return std::nullopt;
    }
    // Some messages are sent twice: the first one ends at the pause.
    if (signal.pulses.size() > frame.size() && signal.pulses[frame.size()].durationUs < PauseUs) {
        return std::nullopt;
    }
    for (std::size_t index = 0; index < frame.size(); ++index) {
        if (!near(frame[index].durationUs, signal.pulses[index].durationUs)) {
            return std::nullopt;
        }
    }
    // A mark and its space together do not change in a receiver.
    std::uint64_t sum = 0;
    for (std::size_t index = 0; index + 1 < frame.size(); index += 2) {
        const std::uint32_t found    = frame[index].durationUs + frame[index + 1].durationUs;
        const std::uint32_t expected = signal.pulses[index].durationUs + signal.pulses[index + 1].durationUs;
        sum += std::max(found, expected) - std::min(found, expected);
    }
    return sum;
}

// The length of each space tells a bit, the lowest first.
std::uint64_t spaceBits(const Pulses& frame, std::uint32_t limit)
{
    std::uint64_t bits = 0;
    for (std::size_t index = 3, bit = 0; index + 1 < frame.size() && bit < 64; index += 2, ++bit) {
        bits |= static_cast<std::uint64_t>(frame[index].durationUs > limit ? 1 : 0) << bit;
    }
    return bits;
}

std::uint32_t part(std::uint64_t bits, int first, int count)
{
    return static_cast<std::uint32_t>(bits >> first & ((1ULL << count) - 1ULL));
}

void addSpaceCandidates(const Pulses& frame, std::vector<IrMessage>& candidates)
{
    if (frame.size() < 5 || frame.size() % 2 == 0) {
        return;
    }
    const std::uint64_t bits = spaceBits(frame, 1100);
    switch ((frame.size() - 3) / 2) {
        case 24: {
            const std::uint64_t rca = spaceBits(frame, 1500);
            candidates.push_back({"RCA", part(rca, 0, 4), part(rca, 4, 8)});
            break;
        }
        case 32:
            candidates.push_back({"NEC", part(bits, 0, 8), part(bits, 16, 8)});
            candidates.push_back({"NECext", part(bits, 0, 16), part(bits, 16, 16)});
            candidates.push_back({"Samsung32", part(bits, 0, 8), part(bits, 16, 8)});
            candidates.push_back({"Pioneer", part(bits, 0, 8), part(bits, 16, 8)});
            break;
        case 42:
            candidates.push_back({"NEC42", part(bits, 0, 13), part(bits, 26, 8)});
            candidates.push_back({"NEC42ext", part(bits, 0, 26), part(bits, 26, 16)});
            break;
        case 48: {
            const std::uint64_t wide    = spaceBits(frame, 864);
            const std::uint32_t vendor  = part(wide, 0, 16);
            const std::uint32_t first   = part(wide, 16, 8);
            const std::uint32_t second  = part(wide, 24, 8);
            const std::uint32_t third   = part(wide, 32, 8);
            const std::uint32_t address = third >> 6U << 24U | vendor << 8U | (first & 0xF0U) | (second & 0xFU);
            candidates.push_back({"Kaseikyo", address, second >> 4U | (third & 0x3FU) << 4U});
            break;
        }
        default:
            break;
    }
}

// The length of each mark tells a bit, the lowest first.
void addSonyCandidates(const Pulses& frame, std::vector<IrMessage>& candidates)
{
    const std::size_t count = frame.size() / 2;
    if (frame.size() % 2 == 0 || (count != 12 && count != 15 && count != 20)) {
        return;
    }
    std::uint32_t bits = 0;
    for (std::size_t bit = 0; bit < count; ++bit) {
        bits |= (frame[2 + bit * 2].durationUs > 900 ? 1U : 0U) << bit;
    }
    candidates.push_back({count == 12 ? "SIRC" : (count == 15 ? "SIRC15" : "SIRC20"), bits >> 7U, bits & 0x7FU});
}

// Levels at each half of a bit, from the given pulse. Empty when a length is not a multiple.
std::vector<bool> halves(const Pulses& frame, std::size_t first, std::uint32_t unit, std::size_t maximum)
{
    std::vector<bool> levels;
    for (std::size_t index = first; index < frame.size(); ++index) {
        const std::uint32_t count = (frame[index].durationUs + unit / 2) / unit;
        if (count == 0 || !near(frame[index].durationUs, count * unit) || levels.size() + count > maximum) {
            return {};
        }
        levels.insert(levels.end(), count, frame[index].high);
    }
    return levels;
}

// Two halves of opposite level for each bit, the highest first.
bool phaseBits(const std::vector<bool>& levels, std::size_t first, int count, bool one_starts_high, std::uint32_t& bits)
{
    bits = 0;
    for (int bit = 0; bit < count; ++bit) {
        const std::size_t index = first + static_cast<std::size_t>(bit) * 2;
        if (levels[index] == levels[index + 1]) {
            return false;
        }
        bits = bits << 1U | (levels[index] == one_starts_high ? 1U : 0U);
    }
    return true;
}

// These have a bit that changes at each press, so they cannot be compared with a message sent again.
bool readRc5(const Pulses& frame, IrMessage& message)
{
    std::vector<bool> levels = halves(frame, 0, 889, 27);
    if (levels.size() < 26) {
        return false;
    }
    // The message starts with a low half, and may end with one.
    levels.insert(levels.begin(), false);
    levels.resize(28, false);
    std::uint32_t bits = 0;
    if (!phaseBits(levels, 0, 14, false, bits) || (bits >> 13U & 1U) == 0) {
        return false;
    }
    const bool extended = (bits >> 12U & 1U) == 0;
    message             = {extended ? "RC5X" : "RC5", bits >> 6U & 0x1FU, (bits & 0x3FU) | (extended ? 0x40U : 0U)};
    return true;
}

bool readRc6(const Pulses& frame, IrMessage& message)
{
    if (frame.size() < 10 || !near(frame[0].durationUs, 2666) || !near(frame[1].durationUs, 889)) {
        return false;
    }
    constexpr std::size_t Halves = 4 * 2 + 2 * 2 + 16 * 2;
    std::vector<bool> levels     = halves(frame, 2, 444, Halves);
    if (levels.size() + 1 < Halves) {
        return false;
    }
    levels.resize(Halves, false);
    std::uint32_t start = 0;
    std::uint32_t bits  = 0;
    // Only mode 0, the one of the remotes of televisions.
    if (!phaseBits(levels, 0, 4, true, start) || start != 0b1000U || levels[8] != levels[9] ||
        levels[10] != levels[11] || levels[8] == levels[10] || !phaseBits(levels, 12, 16, true, bits)) {
        return false;
    }
    message = {"RC6", bits >> 8U, bits & 0xFFU};
    return true;
}

std::optional<IrMessage> read(const Pulses& frame)
{
    std::vector<IrMessage> candidates;
    addSpaceCandidates(frame, candidates);
    addSonyCandidates(frame, candidates);
    std::optional<IrMessage> best;
    std::uint64_t least = 0;
    for (const auto& candidate : candidates) {
        const auto error = distance(candidate, frame);
        if (error && (!best || *error < least)) {
            best  = candidate;
            least = *error;
        }
    }
    if (best) {
        return best;
    }
    IrMessage message;
    if (readRc6(frame, message) || readRc5(frame, message)) {
        return message;
    }
    return std::nullopt;
}

// Averages of the lengths that are close to each other.
std::vector<std::uint32_t> usualLengths(std::vector<std::uint32_t> lengths)
{
    struct Group {
        std::uint64_t sum   = 0;
        std::uint32_t count = 0;

        std::uint32_t average() const
        {
            return static_cast<std::uint32_t>(sum / count);
        }
    };
    std::sort(lengths.begin(), lengths.end());
    std::vector<Group> groups;
    for (const std::uint32_t length : lengths) {
        if (groups.empty() || length > groups.back().average() * 14ULL / 10ULL + 40U) {
            groups.push_back({});
        }
        groups.back().sum += length;
        ++groups.back().count;
    }
    std::stable_sort(groups.begin(), groups.end(),
                     [](const Group& left, const Group& right) { return left.count > right.count; });
    std::vector<std::uint32_t> result;
    for (std::size_t index = 0; index < std::min(groups.size(), MaximumGroups); ++index) {
        result.push_back(groups[index].average());
    }
    std::sort(result.begin(), result.end());
    return result;
}

}  // namespace

namespace ir_analyzer {

Analysis analyze(const IrRawSignal& signal)
{
    Analysis result;
    // Begins and ends with a mark, and the levels alternate.
    Pulses pulses;
    for (const auto& pulse : signal.pulses) {
        if (!pulses.empty() && pulses.back().high == pulse.high) {
            pulses.back().durationUs += pulse.durationUs;
        } else if (pulse.high || !pulses.empty()) {
            pulses.push_back(pulse);
        }
    }
    if (!pulses.empty() && !pulses.back().high) {
        pulses.pop_back();
    }
    if (pulses.empty()) {
        return result;
    }

    std::vector<Pulses> frames(1);
    std::vector<std::uint32_t> marks;
    std::vector<std::uint32_t> spaces;
    for (std::size_t index = 0; index < pulses.size(); ++index) {
        const auto& pulse = pulses[index];
        result.totalUs += pulse.durationUs;
        if (!pulse.high && pulse.durationUs >= PauseUs) {
            frames.emplace_back();
            continue;
        }
        frames.back().push_back(pulse);
        if (index >= 2) {
            (pulse.high ? marks : spaces).push_back(pulse.durationUs);
        }
    }
    result.frames    = static_cast<int>(frames.size());
    result.leadMark  = pulses[0].durationUs;
    result.leadSpace = pulses.size() > 1 ? pulses[1].durationUs : 0;
    result.marks     = usualLengths(std::move(marks));
    result.spaces    = usualLengths(std::move(spaces));

    const auto& first = frames.front();
    result.message    = read(first);
    result.repeat     = first.size() == 3 && near(first[0].durationUs, 9000) && near(first[1].durationUs, 2250) &&
                    near(first[2].durationUs, 560);
    return result;
}

}  // namespace ir_analyzer
