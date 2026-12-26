/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "remote_book.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

namespace {

using namespace remotes;

/*
 * One record per line, fields separated by tabs:
 *   CAPIR   1
 *   R       remote name
 *   B       slot    button name        (of the last remote)
 *   M       macro name
 *   S       slot    wait in ms         (of the last macro)
 *   END     FNV-1a of everything before this line, in hexadecimal
 */
constexpr std::string_view Header      = "CAPIR\t1\n";
constexpr std::string_view Footer      = "END\t";
constexpr std::size_t MaximumFileSize  = 32 * 1024;
constexpr std::uint32_t SonyLeaderMin  = 2100;
constexpr std::uint32_t SonyLeaderMax  = 2700;
constexpr std::uint32_t SonySpaceMax   = 750;
constexpr std::uint32_t SonyPeriodUs   = 45000;
constexpr std::uint32_t SonyMinimumGap = 10000;
constexpr std::uint32_t MaximumPulseUs = 32767;
constexpr int SonyRepeats              = 3;

std::uint32_t checksum(std::string_view text)
{
    std::uint32_t hash = 2166136261U;
    for (const char character : text) {
        hash = (hash ^ static_cast<std::uint8_t>(character)) * 16777619U;
    }
    return hash;
}

bool validName(std::string_view name)
{
    return !name.empty() && name.size() <= MaximumNameSize &&
           std::all_of(name.begin(), name.end(), [](char character) { return character >= ' ' && character <= '~'; });
}

bool parseNumber(std::string_view text, std::uint32_t& value, int base = 10)
{
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value, base);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool validSlot(std::uint32_t slot)
{
    return slot < CopySlotCount || (slot >= FirstSlot && slot < IrStoredSlotCount);
}

bool parseLine(std::string_view line, Book& book)
{
    if (line.size() < 3 || line[1] != '\t') {
        return false;
    }
    const std::string_view rest = line.substr(2);
    const char kind             = line[0];
    if (kind == 'R') {
        book.remotes.push_back({std::string(rest), {}});
        return validName(rest) && book.remotes.size() <= MaximumRemotes;
    }
    if (kind == 'M') {
        book.macros.push_back({std::string(rest), {}});
        return validName(rest) && book.macros.size() <= MaximumMacros;
    }

    const std::size_t tab = rest.find('\t');
    std::uint32_t slot    = 0;
    if (tab == std::string_view::npos || !parseNumber(rest.substr(0, tab), slot) || !validSlot(slot)) {
        return false;
    }
    const std::string_view last = rest.substr(tab + 1);
    if (kind == 'B' && !book.remotes.empty()) {
        auto& buttons = book.remotes.back().buttons;
        buttons.push_back({std::string(last), slot});
        return validName(last) && slot >= FirstSlot && buttons.size() <= MaximumButtons;
    }
    if (kind == 'S' && !book.macros.empty()) {
        std::uint32_t wait = 0;
        auto& steps        = book.macros.back().steps;
        const bool valid   = parseNumber(last, wait) && wait <= MaximumWaitMs;
        steps.push_back({slot, wait});
        return valid && steps.size() <= MaximumSteps;
    }
    return false;
}

LoadResult readBook(const std::string& path, Book& book)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return errno == ENOENT ? LoadResult::Empty : LoadResult::Damaged;
    }
    std::string text;
    std::array<char, 512> buffer;
    std::size_t count = 0;
    while (text.size() <= MaximumFileSize && (count = std::fread(buffer.data(), 1, buffer.size(), file)) > 0) {
        text.append(buffer.data(), count);
    }
    std::fclose(file);
    return parseBook(text, book) ? LoadResult::Loaded : LoadResult::Damaged;
}

struct BookPaths {
    std::string current   = GetHAL().fileSystemPath("ir/remotes.dat");
    std::string backup    = GetHAL().fileSystemPath("ir/remotes.bak");
    std::string temporary = GetHAL().fileSystemPath("ir/remotes.tmp");
    std::string damaged   = GetHAL().fileSystemPath("ir/remotes.bad");
};

}  // namespace

namespace remotes {

std::string serializeBook(const Book& book)
{
    std::string text(Header);
    for (const auto& remote : book.remotes) {
        text += "R\t" + remote.name + "\n";
        for (const auto& button : remote.buttons) {
            text += "B\t" + std::to_string(button.slot) + "\t" + button.name + "\n";
        }
    }
    for (const auto& macro : book.macros) {
        text += "M\t" + macro.name + "\n";
        for (const auto& step : macro.steps) {
            text += "S\t" + std::to_string(step.slot) + "\t" + std::to_string(step.waitMs) + "\n";
        }
    }
    char footer[24] = {};
    std::snprintf(footer, sizeof(footer), "END\t%08x\n", static_cast<unsigned>(checksum(text)));
    return text + footer;
}

bool parseBook(std::string_view text, Book& book)
{
    const std::size_t footer = text.rfind(Footer);
    std::uint32_t expected   = 0;
    if (text.substr(0, Header.size()) != Header || footer == std::string_view::npos || footer < Header.size() ||
        text.back() != '\n' ||
        !parseNumber(text.substr(footer + Footer.size(), text.size() - footer - Footer.size() - 1), expected, 16) ||
        expected != checksum(text.substr(0, footer))) {
        return false;
    }

    Book parsed;
    std::string_view lines = text.substr(Header.size(), footer - Header.size());
    while (!lines.empty()) {
        const std::size_t end = lines.find('\n');
        if (end == std::string_view::npos || !parseLine(lines.substr(0, end), parsed)) {
            return false;
        }
        lines.remove_prefix(end + 1);
    }
    book = std::move(parsed);
    return true;
}

std::optional<std::size_t> findFreeSlot(const Book& book)
{
    std::array<bool, IrStoredSlotCount> used = {};
    for (const auto& remote : book.remotes) {
        for (const auto& button : remote.buttons) {
            used[button.slot] = true;
        }
    }
    const auto found = std::find(used.begin() + FirstSlot, used.end(), false);
    if (found == used.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - used.begin());
}

void removeSteps(Book& book, std::size_t slot)
{
    for (auto& macro : book.macros) {
        auto& steps = macro.steps;
        steps.erase(std::remove_if(steps.begin(), steps.end(), [slot](const Step& step) { return step.slot == slot; }),
                    steps.end());
    }
}

LoadResult loadBook(Book& book)
{
    const BookPaths paths;
    const LoadResult current = readBook(paths.current, book);
    if (current == LoadResult::Loaded || readBook(paths.backup, book) == LoadResult::Loaded) {
        return LoadResult::Loaded;
    }
    if (current == LoadResult::Damaged) {
        // Keep it for recovery instead of overwriting it with the next change.
        std::remove(paths.damaged.c_str());
        std::rename(paths.current.c_str(), paths.damaged.c_str());
    }
    return current;
}

bool saveBook(const Book& book)
{
    const BookPaths paths;
    const std::string text = serializeBook(book);
    if (paths.current.empty() || !GetHAL().ensureFileSystemDirectory("ir")) {
        return false;
    }
    std::FILE* file = std::fopen(paths.temporary.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    bool success = std::fwrite(text.data(), 1, text.size(), file) == text.size() && std::fflush(file) == 0 &&
                   fsync(fileno(file)) == 0;
    success = std::fclose(file) == 0 && success;
    if (!success) {
        std::remove(paths.temporary.c_str());
        return false;
    }

    // FAT cannot rename over an existing file. A damaged current file must not replace a good backup.
    Book previous;
    if (readBook(paths.current, previous) == LoadResult::Loaded) {
        std::remove(paths.backup.c_str());
        if (std::rename(paths.current.c_str(), paths.backup.c_str()) != 0) {
            return false;
        }
    } else {
        std::remove(paths.current.c_str());
    }
    return std::rename(paths.temporary.c_str(), paths.current.c_str()) == 0;
}

IrRawSignal withRequiredRepeats(IrRawSignal signal)
{
    const std::size_t count = signal.pulses.size();
    // SIRC frames: a 2.4 ms mark, a short space, then 12, 15 or 20 bits. RC6 starts with a longer space.
    if ((count != 25 && count != 31 && count != 41) || signal.pulses.front().durationUs < SonyLeaderMin ||
        signal.pulses.front().durationUs > SonyLeaderMax || signal.pulses[1].durationUs > SonySpaceMax) {
        return signal;
    }
    std::uint32_t duration = 0;
    for (const auto& pulse : signal.pulses) {
        duration += pulse.durationUs;
    }
    const std::uint32_t gap =
        std::clamp(duration < SonyPeriodUs ? SonyPeriodUs - duration : 0, SonyMinimumGap, MaximumPulseUs);
    const std::vector<IrRawPulse> frame = signal.pulses;
    for (int repeat = 1; repeat < SonyRepeats; ++repeat) {
        signal.pulses.push_back({false, gap});
        signal.pulses.insert(signal.pulses.end(), frame.begin(), frame.end());
    }
    return signal;
}

}  // namespace remotes
