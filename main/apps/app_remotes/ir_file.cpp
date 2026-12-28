/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ir_file.h"

#include "clean_signal.h"
#include "ir_protocol.h"
#include "remote_book.h"

#include <algorithm>
#include <apps/common/list_view/list_view.h>
#include <charconv>
#include <cstdio>

namespace {

using namespace remotes;

constexpr std::uint32_t MaximumPulseUs = 32767;
// Between two repeats of a signal.
constexpr std::uint32_t LongPauseUs    = 5000;
constexpr std::uint32_t MaximumPauseUs = 1000000;
constexpr std::uint32_t MinimumCarrier = 20000;
constexpr std::uint32_t MaximumCarrier = 60000;

struct Entry {
    std::string_view type;
    std::string_view protocol;
    std::string_view address;
    std::string_view command;
    std::string_view frequency;
    std::string_view duty;
    std::string_view data;
};

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

std::string_view nextWord(std::string_view& text)
{
    text                        = trimmed(text);
    const std::string_view word = text.substr(0, text.find(' '));
    text.remove_prefix(word.size());
    return word;
}

// Takes one line from the text. False when it has no field.
bool nextField(std::string_view& text, std::string_view& key, std::string_view& value)
{
    const std::size_t end       = std::min(text.find('\n'), text.size());
    const std::string_view line = trimmed(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    const std::size_t colon = line.find(':');
    if (line.empty() || line.front() == '#' || colon == std::string_view::npos) {
        return false;
    }
    key   = trimmed(line.substr(0, colon));
    value = trimmed(line.substr(colon + 1));
    return true;
}

template <typename Number>
bool parseNumber(std::string_view text, Number& value, int base = 10)
{
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value, base);
    return !text.empty() && result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

// Four bytes in hexadecimal, the lowest first.
bool parseBytes(std::string_view text, std::uint32_t& value)
{
    value = 0;
    for (unsigned index = 0; index < 4; ++index) {
        const std::string_view word = nextWord(text);
        std::uint32_t byte          = 0;
        if (word.size() != 2 || !parseNumber(word, byte, 16)) {
            return false;
        }
        value |= byte << (index * 8U);
    }
    return trimmed(text).empty();
}

// A fraction such as 0.330000, in thousandths.
bool parseDuty(std::string_view text, std::uint16_t& permille)
{
    const std::size_t point = text.find('.');
    unsigned whole          = 0;
    if (!parseNumber(text.substr(0, point), whole) || whole > 1) {
        return false;
    }
    unsigned value = whole;
    for (std::size_t digit = 0; digit < 3; ++digit) {
        const std::size_t index = point == std::string_view::npos ? text.size() : point + 1 + digit;
        const char character    = index < text.size() ? text[index] : '0';
        if (character < '0' || character > '9') {
            return false;
        }
        value = value * 10 + static_cast<unsigned>(character - '0');
    }
    permille = static_cast<std::uint16_t>(value);
    return value > 0 && value < 1000;
}

bool readRaw(const Entry& entry, IrRawSignal& signal)
{
    if (!parseNumber(entry.frequency, signal.carrierFrequency) || signal.carrierFrequency < MinimumCarrier ||
        signal.carrierFrequency > MaximumCarrier || !parseDuty(entry.duty, signal.dutyPermille)) {
        return false;
    }
    auto& pulses          = signal.pulses;
    std::string_view data = entry.data;
    bool high             = true;
    // Where the signal can end: before a long pause.
    std::size_t cut = 0;
    bool truncated  = false;
    while (!(data = trimmed(data)).empty()) {
        std::uint32_t duration = 0;
        if (!parseNumber(nextWord(data), duration) || duration == 0 ||
            duration > (high ? MaximumPulseUs : MaximumPauseUs)) {
            return false;
        }
        if (!high && duration >= LongPauseUs) {
            cut = pulses.size();
        }
        // The transmitter only takes short parts.
        while (duration > 0) {
            const std::uint32_t part = std::min(duration, MaximumPulseUs);
            pulses.push_back({high, part});
            duration -= part;
        }
        if (pulses.size() > IrMaximumSentPulseCount) {
            truncated = true;
            break;
        }
        high = !high;
    }
    if (truncated) {
        pulses.resize(cut);
    }
    while (!pulses.empty() && !pulses.back().high) {
        pulses.pop_back();
    }
    return !pulses.empty();
}

bool readEntry(const Entry& entry, IrRawSignal& signal)
{
    if (entry.type == "raw") {
        return readRaw(entry, signal);
    }
    IrMessage message;
    message.protocol = std::string(entry.protocol);
    return entry.type == "parsed" && parseBytes(entry.address, message.address) &&
           parseBytes(entry.command, message.command) && encodeMessage(message, signal);
}

std::string bytesText(std::uint32_t value)
{
    char text[12] = {};
    std::snprintf(text, sizeof(text), "%02X %02X %02X %02X", static_cast<unsigned>(value & 0xFFU),
                  static_cast<unsigned>(value >> 8U & 0xFFU), static_cast<unsigned>(value >> 16U & 0xFFU),
                  static_cast<unsigned>(value >> 24U));
    return text;
}

}  // namespace

namespace remotes {

bool indexIrFile(std::string_view text,
                 const std::function<bool(std::string_view name, std::string_view lines)>& onSignal)
{
    bool typed     = false;
    bool versioned = false;
    std::string_view name;
    const char* start = nullptr;

    // Some editors write a mark at the start of the file.
    if (text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);
    }
    while (!text.empty()) {
        const char* const position = text.data();
        std::string_view key;
        std::string_view value;
        if (!nextField(text, key, value)) {
            continue;
        }
        if (!typed) {
            if (key != "Filetype" || (value != "IR signals file" && value != "IR library file")) {
                return false;
            }
            typed = true;
        } else if (!versioned) {
            if (key != "Version" || value != "1") {
                return false;
            }
            versioned = true;
        } else if (key == "name") {
            if (start != nullptr && !onSignal(name, {start, static_cast<std::size_t>(position - start)})) {
                return true;
            }
            name  = value.empty() ? std::string_view("Button") : value;
            start = text.data();
        }
    }
    if (start != nullptr) {
        onSignal(name, {start, static_cast<std::size_t>(text.data() - start)});
    }
    return versioned;
}

bool readIrSignal(std::string_view lines, IrRawSignal& signal)
{
    constexpr std::pair<std::string_view, std::string_view Entry::*> Fields[] = {
        {"type", &Entry::type},       {"protocol", &Entry::protocol},   {"address", &Entry::address},
        {"command", &Entry::command}, {"frequency", &Entry::frequency}, {"duty_cycle", &Entry::duty},
        {"data", &Entry::data},
    };
    signal = {};
    Entry entry;
    while (!lines.empty()) {
        std::string_view key;
        std::string_view value;
        if (nextField(lines, key, value)) {
            for (const auto& [name, field] : Fields) {
                if (key == name) {
                    entry.*field = value;
                }
            }
        }
    }
    return readEntry(entry, signal);
}

IrFileResult readIrFile(std::string_view text,
                        const std::function<bool(std::string_view name, IrRawSignal signal)>& onSignal)
{
    IrFileResult result;
    result.valid = indexIrFile(text, [&result, &onSignal](std::string_view name, std::string_view lines) {
        IrRawSignal signal;
        if (!readIrSignal(lines, signal)) {
            ++result.skipped;
            return true;
        }
        return onSignal(name, std::move(signal));
    });
    return result;
}

std::string irFileHeader()
{
    return "Filetype: IR signals file\nVersion: 1\n";
}

std::string irFileSignal(std::string_view name, const IrRawSignal& signal)
{
    std::string text = "#\nname: " + std::string(name) + "\n";
    if (const auto message = onlyMessage(signal); message) {
        return text + "type: parsed\nprotocol: " + message->protocol + "\naddress: " + bytesText(message->address) +
               "\ncommand: " + bytesText(message->command) + "\n";
    }
    char duty[12] = {};
    std::snprintf(duty, sizeof(duty), "0.%03u000", static_cast<unsigned>(signal.dutyPermille % 1000U));
    text += "type: raw\nfrequency: " + std::to_string(signal.carrierFrequency) + "\nduty_cycle: " + duty + "\ndata:";
    // Durations alternate, starting with a mark.
    std::uint32_t duration = 0;
    bool high              = true;
    for (const auto& pulse : signal.pulses) {
        if (pulse.high != high) {
            if (duration == 0) {
                continue;
            }
            text += " " + std::to_string(duration);
            duration = 0;
            high     = pulse.high;
        }
        duration += pulse.durationUs;
    }
    return text + " " + std::to_string(duration) + "\n";
}

std::string shortName(std::string_view text, std::string_view fallback)
{
    std::string name = ::view::asciiText(text);
    std::replace(name.begin(), name.end(), '_', ' ');
    name = std::string(trimmed(name)).substr(0, MaximumNameSize);
    name = std::string(trimmed(name));
    return name.empty() ? std::string(fallback) : name;
}

}  // namespace remotes
