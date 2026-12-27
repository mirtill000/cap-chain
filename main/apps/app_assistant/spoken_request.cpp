/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "spoken_request.h"

#include <algorithm>
#include <utility>

namespace {

constexpr std::size_t HeaderSize = 44;
// A multiple of three bytes, so that the parts of the text join.
constexpr std::size_t PartSize      = 3072;
constexpr std::uint32_t NoBlock     = 0xFFFFFFFF;
constexpr std::uint32_t BlockLength = static_cast<std::uint32_t>(audio::AdpcmBlockSamples);

}  // namespace

namespace assistant {

void appendBase64(const std::uint8_t* bytes, std::size_t count, std::string& text)
{
    constexpr char Digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (std::size_t index = 0; index < count; index += 3) {
        const std::size_t left = count - index;
        const unsigned value   = static_cast<unsigned>(bytes[index]) << 16U |
                               (left > 1 ? static_cast<unsigned>(bytes[index + 1]) << 8U : 0U) |
                               (left > 2 ? static_cast<unsigned>(bytes[index + 2]) : 0U);
        text += Digits[value >> 18U];
        text += Digits[value >> 12U & 0x3FU];
        text += left > 1 ? Digits[value >> 6U & 0x3FU] : '=';
        text += left > 2 ? Digits[value & 0x3FU] : '=';
    }
}

SpokenRequest::SpokenRequest(std::shared_ptr<const audio::AdpcmClip> clip, std::string before, std::string after)
    : _clip(std::move(clip)), _before(std::move(before)), _after(std::move(after)), _block_index(NoBlock)
{
    const auto info = _clip->info();
    _samples = static_cast<std::uint32_t>(static_cast<std::uint64_t>(info.samples()) * SampleRate / info.sampleRate);
}

std::uint32_t SpokenRequest::soundSize() const
{
    return static_cast<std::uint32_t>(HeaderSize) + _samples * 2;
}

std::size_t SpokenRequest::size() const
{
    return _before.size() + (static_cast<std::size_t>(soundSize()) + 2) / 3 * 4 + _after.size();
}

void SpokenRequest::addHeader()
{
    const auto put = [this](std::uint32_t value, int bytes) {
        for (int index = 0; index < bytes; ++index) {
            _bytes.push_back(static_cast<std::uint8_t>(value >> (index * 8)));
        }
    };
    const auto tag = [this](const char* text) { _bytes.insert(_bytes.end(), text, text + 4); };
    tag("RIFF");
    put(soundSize() - 8, 4);
    tag("WAVE");
    tag("fmt ");
    put(16, 4);
    put(1, 2);
    put(1, 2);
    put(SampleRate, 4);
    put(SampleRate * 2, 4);
    put(2, 2);
    put(16, 2);
    tag("data");
    put(_samples * 2, 4);
}

// Indexes only grow, by a few samples at a time.
std::int16_t SpokenRequest::source(std::uint32_t index)
{
    const std::uint32_t block = std::min(index / BlockLength, _clip->info().blocks - 1);
    if (block + 1 == _block_index) {
        return _last_sample;
    }
    if (block != _block_index) {
        _last_sample = _block.empty() ? std::int16_t{0} : _block.back();
        _block.clear();
        audio::decodeAdpcmBlock(_clip->block(block), _block);
        _block_index = block;
    }
    return _block[std::min(index - block * BlockLength, BlockLength - 1)];
}

void SpokenRequest::addSamples(std::size_t size)
{
    const std::uint32_t rate = _clip->info().sampleRate;
    while (_made < _samples && _bytes.size() < size) {
        // Between two samples of the recording.
        const std::uint64_t position = static_cast<std::uint64_t>(_made) * rate;
        const auto index             = static_cast<std::uint32_t>(position / SampleRate);
        const auto rest              = static_cast<std::int32_t>(position % SampleRate);
        const std::int32_t first     = source(index);
        const std::int32_t second    = source(index + 1);
        const auto value =
            static_cast<std::uint16_t>(first + static_cast<std::int32_t>(static_cast<std::int64_t>(second - first) *
                                                                         rest / static_cast<std::int32_t>(SampleRate)));
        _bytes.push_back(static_cast<std::uint8_t>(value));
        _bytes.push_back(static_cast<std::uint8_t>(value >> 8U));
        ++_made;
    }
}

bool SpokenRequest::next(std::string& part)
{
    switch (_stage) {
        case Stage::Before:
            part = _before;
            addHeader();
            _stage = Stage::Sound;
            return true;
        case Stage::Sound: {
            addSamples(PartSize);
            const bool last         = _made == _samples && _bytes.size() <= PartSize;
            const std::size_t count = last ? _bytes.size() : PartSize;
            part.clear();
            appendBase64(_bytes.data(), count, part);
            _bytes.erase(_bytes.begin(), _bytes.begin() + static_cast<std::ptrdiff_t>(count));
            _stage = last ? Stage::After : Stage::Sound;
            return true;
        }
        case Stage::After:
            part   = _after;
            _stage = Stage::End;
            return true;
        default:
            return false;
    }
}

}  // namespace assistant
