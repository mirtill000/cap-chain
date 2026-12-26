/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "adpcm_clip.h"

#include <algorithm>
#include <cstring>

namespace {

constexpr std::array<std::int16_t, 89> Steps = {
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};
constexpr std::array<int, 8> IndexChanges = {-1, -1, -1, -1, 2, 4, 6, 8};

constexpr std::uint16_t FormatImaAdpcm = 0x11;

struct Predictor {
    int value = 0;
    int index = 0;

    int apply(unsigned code)
    {
        const int step = Steps[static_cast<std::size_t>(index)];
        int difference = step >> 3;
        if ((code & 4U) != 0) {
            difference += step;
        }
        if ((code & 2U) != 0) {
            difference += step >> 1;
        }
        if ((code & 1U) != 0) {
            difference += step >> 2;
        }
        value = std::clamp((code & 8U) != 0 ? value - difference : value + difference, -32768, 32767);
        index = std::clamp(index + IndexChanges[code & 7U], 0, static_cast<int>(Steps.size()) - 1);
        return value;
    }

    unsigned encode(int sample)
    {
        int step       = Steps[static_cast<std::size_t>(index)];
        int difference = sample - value;
        unsigned code  = 0;
        if (difference < 0) {
            code       = 8;
            difference = -difference;
        }
        for (unsigned bit = 4; bit != 0; bit >>= 1U) {
            if (difference >= step) {
                code |= bit;
                difference -= step;
            }
            step >>= 1;
        }
        apply(code);
        return code;
    }
};

void put(std::uint8_t*& output, std::uint32_t value, int bytes)
{
    for (int index = 0; index < bytes; ++index) {
        *output++ = static_cast<std::uint8_t>(value >> (index * 8));
    }
}

void put(std::uint8_t*& output, const char* tag)
{
    std::memcpy(output, tag, 4);
    output += 4;
}

}  // namespace

namespace audio {

std::array<std::uint8_t, AdpcmHeaderSize> adpcmHeader(const AdpcmInfo& info)
{
    const std::uint32_t data_size = info.blocks * static_cast<std::uint32_t>(AdpcmBlockSize);
    std::array<std::uint8_t, AdpcmHeaderSize> header{};
    std::uint8_t* output = header.data();
    put(output, "RIFF");
    put(output, static_cast<std::uint32_t>(AdpcmHeaderSize) - 8 + data_size, 4);
    put(output, "WAVE");
    put(output, "fmt ");
    put(output, 20, 4);
    put(output, FormatImaAdpcm, 2);
    put(output, 1, 2);
    put(output, info.sampleRate, 4);
    put(output, info.sampleRate * static_cast<std::uint32_t>(AdpcmBlockSize) / AdpcmBlockSamples, 4);
    put(output, AdpcmBlockSize, 2);
    put(output, 4, 2);
    put(output, 2, 2);
    put(output, AdpcmBlockSamples, 2);
    put(output, "fact");
    put(output, 4, 4);
    put(output, info.samples(), 4);
    put(output, "data");
    put(output, data_size, 4);
    return header;
}

bool readAdpcmHeader(const std::uint8_t* data, std::size_t size, AdpcmInfo& info)
{
    if (size < AdpcmHeaderSize) {
        return false;
    }
    const auto read32 = [data](std::size_t offset) {
        return static_cast<std::uint32_t>(data[offset]) | static_cast<std::uint32_t>(data[offset + 1]) << 8U |
               static_cast<std::uint32_t>(data[offset + 2]) << 16U |
               static_cast<std::uint32_t>(data[offset + 3]) << 24U;
    };
    AdpcmInfo read;
    read.sampleRate     = read32(24);
    read.blocks         = read32(56) / static_cast<std::uint32_t>(AdpcmBlockSize);
    const auto expected = adpcmHeader(read);
    if (read.sampleRate == 0 || !std::equal(expected.begin(), expected.end(), data)) {
        return false;
    }
    info = read;
    return true;
}

void decodeAdpcmBlock(const std::uint8_t* block, std::vector<std::int16_t>& samples)
{
    Predictor predictor;
    predictor.value = static_cast<std::int16_t>(block[0] | block[1] << 8U);
    predictor.index = std::min<int>(block[2], static_cast<int>(Steps.size()) - 1);
    samples.push_back(static_cast<std::int16_t>(predictor.value));
    for (std::size_t index = 4; index < AdpcmBlockSize; ++index) {
        samples.push_back(static_cast<std::int16_t>(predictor.apply(block[index] & 0x0FU)));
        samples.push_back(static_cast<std::int16_t>(predictor.apply(block[index] >> 4U)));
    }
}

void AdpcmClip::add(const std::int16_t* samples, std::size_t count)
{
    while (count > 0) {
        const std::size_t part = std::min(count, _pending.size() - _pending_count);
        std::copy_n(samples, part, _pending.begin() + static_cast<std::ptrdiff_t>(_pending_count));
        _pending_count += part;
        samples += part;
        count -= part;
        if (_pending_count == _pending.size()) {
            encodeBlock();
            _pending_count = 0;
        }
    }
}

void AdpcmClip::finish(std::size_t unwanted_samples)
{
    const std::size_t unwanted = unwanted_samples > _pending_count
                                     ? (unwanted_samples - _pending_count + AdpcmBlockSamples - 1) / AdpcmBlockSamples
                                     : 0;
    _blocks -= std::min(_blocks, unwanted);
    _pending_count = 0;
}

void AdpcmClip::encodeBlock()
{
    if (_blocks % BlocksPerPart == 0) {
        _parts.emplace_back();
        _parts.back().reserve(BlocksPerPart * AdpcmBlockSize);
    }
    auto& part = _parts.back();
    Predictor predictor{_pending[0], _step_index};
    part.push_back(static_cast<std::uint8_t>(_pending[0]));
    part.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(_pending[0]) >> 8U));
    part.push_back(static_cast<std::uint8_t>(_step_index));
    part.push_back(0);
    for (std::size_t index = 1; index < _pending.size(); index += 2) {
        const unsigned low  = predictor.encode(_pending[index]);
        const unsigned high = predictor.encode(_pending[index + 1]);
        part.push_back(static_cast<std::uint8_t>(low | high << 4U));
    }
    _step_index = predictor.index;
    ++_blocks;
}

bool AdpcmClip::write(std::FILE* file, std::atomic<int>& progress) const
{
    const auto header       = adpcmHeader(info());
    bool success            = std::fwrite(header.data(), 1, header.size(), file) == header.size();
    std::size_t left        = _blocks * AdpcmBlockSize;
    const std::size_t total = left;
    for (const auto& part : _parts) {
        for (std::size_t offset = 0; success && left > 0 && offset < part.size();) {
            const std::size_t count = std::min({part.size() - offset, left, std::size_t{4096}});
            success                 = std::fwrite(part.data() + offset, 1, count, file) == count;
            offset += count;
            left -= count;
            progress = static_cast<int>((total - left) * 100 / total);
        }
    }
    return success && left == 0;
}

}  // namespace audio
