/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "memo_data.h"

#include <algorithm>
#include <apps/common/web/web_page.h>
#include <array>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

constexpr char Folder[]              = "memo";
constexpr std::size_t MaximumAddress = 120;
constexpr std::string_view Scheme    = "http://";

constexpr std::string_view PageHead =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
    "<title>Voice Memos</title><style>body{font:18px system-ui;background:#fbded6;color:#8c3f2f;max-width:26em;"
    "margin:auto;padding:16px}section{background:#fffaf8;border-radius:16px;margin:0 0 16px;padding:8px 16px 16px}"
    "h1{font-size:20px}input{display:block;width:100%;box-sizing:border-box;font:inherit;padding:10px;margin:0 0 14px;"
    "border:2px solid #f3c6ba;border-radius:10px}button{font:inherit;font-weight:600;width:100%;padding:14px;"
    "border:0;border-radius:16px;background:#ef8f78;color:#fff}</style>";

bool readInfo(std::FILE* file, audio::AdpcmInfo& info)
{
    std::array<std::uint8_t, audio::AdpcmHeaderSize> header{};
    return std::fread(header.data(), 1, header.size(), file) == header.size() &&
           audio::readAdpcmHeader(header.data(), header.size(), info);
}

std::string dateText(std::time_t time)
{
    std::tm local = {};
    // Before 2024 the clock had not been set.
    if (time < 1704067200 || localtime_r(&time, &local) == nullptr) {
        return {};
    }
    char text[20] = {};
    std::strftime(text, sizeof(text), "%d %b %H:%M", &local);
    return text;
}

// Value of "M0012.WAV", in any case, or 0.
int numberOf(std::string_view name)
{
    if (name.size() != 9 || (name[0] != 'M' && name[0] != 'm') ||
        (name.substr(5) != ".WAV" && name.substr(5) != ".wav")) {
        return 0;
    }
    int number        = 0;
    const auto result = std::from_chars(name.data() + 1, name.data() + 5, number);
    return result.ec == std::errc{} && result.ptr == name.data() + 5 ? number : 0;
}

int hexadecimal(char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    character = static_cast<char>(character | 0x20);
    return character >= 'a' && character <= 'f' ? character - 'a' + 10 : -1;
}

}  // namespace

namespace voice_memos {

std::string memoPath(int number)
{
    char name[20] = {};
    std::snprintf(name, sizeof(name), "%s/M%04d.WAV", Folder, number);
    return GetHAL().fileSystemPath(name);
}

std::vector<Memo> listMemos()
{
    std::vector<Memo> memos;
    DIR* folder = opendir(GetHAL().fileSystemPath(Folder).c_str());
    if (folder == nullptr) {
        return memos;
    }
    while (const dirent* entry = readdir(folder)) {
        const int number = numberOf(entry->d_name);
        if (number == 0) {
            continue;
        }
        std::FILE* file = std::fopen(memoPath(number).c_str(), "rb");
        audio::AdpcmInfo info;
        if (file != nullptr) {
            if (readInfo(file, info)) {
                struct stat details = {};
                const bool dated    = stat(memoPath(number).c_str(), &details) == 0;
                memos.push_back({number, (info.samples() + info.sampleRate / 2) / info.sampleRate,
                                 dated ? dateText(details.st_mtime) : std::string()});
            }
            std::fclose(file);
        }
    }
    closedir(folder);
    std::sort(memos.begin(), memos.end(), [](const Memo& a, const Memo& b) { return a.number > b.number; });
    return memos;
}

int nextNumber(const std::vector<Memo>& memos)
{
    if (memos.size() >= static_cast<std::size_t>(MaximumMemos)) {
        return 0;
    }
    const int next = memos.empty() ? 1 : memos.front().number + 1;
    return next <= 9999 ? next : 0;
}

bool saveMemo(const audio::AdpcmClip& clip, int number, std::atomic<int>& progress)
{
    const std::string temporary = GetHAL().fileSystemPath("memo/SAVE.TMP");
    if (temporary.empty() || !GetHAL().ensureFileSystemDirectory(Folder)) {
        return false;
    }
    std::FILE* file = std::fopen(temporary.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    bool success = clip.write(file, progress) && std::fflush(file) == 0 && fsync(fileno(file)) == 0;
    success      = std::fclose(file) == 0 && success;
    success      = success && std::rename(temporary.c_str(), memoPath(number).c_str()) == 0;
    if (!success) {
        std::remove(temporary.c_str());
    }
    return success;
}

bool deleteMemo(int number)
{
    return std::remove(memoPath(number).c_str()) == 0;
}

bool readMemo(int number, std::uint32_t first_block, std::uint32_t blocks, std::vector<std::int16_t>& samples)
{
    samples.clear();
    std::FILE* file = std::fopen(memoPath(number).c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    audio::AdpcmInfo info;
    if (readInfo(file, info) && info.sampleRate == GetHAL().getAudioSampleRate() && first_block < info.blocks) {
        const std::uint32_t count = std::min(blocks, info.blocks - first_block);
        std::vector<std::uint8_t> data(count * audio::AdpcmBlockSize);
        const long offset = static_cast<long>(audio::AdpcmHeaderSize + first_block * audio::AdpcmBlockSize);
        if (std::fseek(file, offset, SEEK_SET) == 0 && std::fread(data.data(), 1, data.size(), file) == data.size()) {
            samples.reserve(count * audio::AdpcmBlockSamples);
            for (std::uint32_t block = 0; block < count; ++block) {
                audio::decodeAdpcmBlock(data.data() + block * audio::AdpcmBlockSize, samples);
            }
        }
    }
    std::fclose(file);
    return !samples.empty();
}

bool isLocalEndpoint(std::string_view text)
{
    if (text.size() > MaximumAddress || text.substr(0, Scheme.size()) != Scheme ||
        std::any_of(text.begin(), text.end(), [](char character) { return character <= ' ' || character > '~'; })) {
        return false;
    }
    text.remove_prefix(Scheme.size());
    std::string_view host = text.substr(0, text.find_first_of("/?#"));
    if (const std::size_t colon = host.find(':'); colon != std::string_view::npos) {
        const std::string_view port = host.substr(colon + 1);
        unsigned value              = 0;
        const auto result           = std::from_chars(port.data(), port.data() + port.size(), value);
        if (result.ec != std::errc{} || result.ptr != port.data() + port.size() || value == 0 || value > 65535) {
            return false;
        }
        host = host.substr(0, colon);
    }
    std::array<unsigned, 4> numbers{};
    for (std::size_t index = 0; index < numbers.size(); ++index) {
        const std::size_t dot      = index < 3 ? host.find('.') : host.size();
        const std::string_view one = host.substr(0, dot);
        // A leading zero can mean another base.
        if (dot == std::string_view::npos || one.empty() || one.size() > 3 || (one.size() > 1 && one[0] == '0')) {
            return false;
        }
        const auto result = std::from_chars(one.data(), one.data() + one.size(), numbers[index]);
        if (result.ec != std::errc{} || result.ptr != one.data() + one.size() || numbers[index] > 255) {
            return false;
        }
        host.remove_prefix(std::min(dot + 1, host.size()));
    }
    return numbers[0] == 10 || (numbers[0] == 172 && numbers[1] >= 16 && numbers[1] <= 31) ||
           (numbers[0] == 192 && numbers[1] == 168) || (numbers[0] == 169 && numbers[1] == 254);
}

std::string durationText(std::uint32_t seconds)
{
    char text[16] = {};
    std::snprintf(text, sizeof(text), "%u:%02u", static_cast<unsigned>(seconds / 60),
                  static_cast<unsigned>(seconds % 60));
    return text;
}

std::string formPage(const std::string& endpoint)
{
    return std::string(PageHead) +
           "<form method=post><section><h1>Send memos to</h1><p>An address of your network that accepts a WAV file "
           "with POST, such as http://192.168.1.5:8000/memo</p><input name=url autocomplete=off inputmode=url "
           "maxlength=120 value=\"" +
           common::htmlText(endpoint) + "\"></section><button>Save</button></form></html>";
}

std::string answerPage(bool success)
{
    return std::string(PageHead) + "<section><h1>" + (success ? "Saved" : "Not saved") + "</h1><p>" +
           (success ? "You can close this page."
                    : "Use http and the number of a device of your network. Go back and try again.") +
           "</p></section></html>";
}

bool applyForm(const std::string& body, std::string& endpoint)
{
    constexpr std::string_view Key = "url=";
    if (body.compare(0, Key.size(), Key) != 0) {
        return false;
    }
    std::string value;
    for (std::size_t index = Key.size(); index < body.size() && body[index] != '&'; ++index) {
        if (body[index] == '%' && index + 2 < body.size() && hexadecimal(body[index + 1]) >= 0 &&
            hexadecimal(body[index + 2]) >= 0) {
            value += static_cast<char>(hexadecimal(body[index + 1]) * 16 + hexadecimal(body[index + 2]));
            index += 2;
        } else if (body[index] != '+') {
            value += body[index];
        }
    }
    if (!value.empty() && !isLocalEndpoint(value)) {
        return false;
    }
    endpoint = value;
    return true;
}

}  // namespace voice_memos
