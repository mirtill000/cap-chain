/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace audio {

// Mono WAV files with IMA ADPCM: four bits for each sample, in blocks that can be read on their own.
inline constexpr std::size_t AdpcmBlockSize    = 512;
inline constexpr std::size_t AdpcmBlockSamples = (AdpcmBlockSize - 4) * 2 + 1;
inline constexpr std::size_t AdpcmHeaderSize   = 60;

struct AdpcmInfo {
    std::uint32_t sampleRate = 0;
    std::uint32_t blocks     = 0;

    std::uint32_t samples() const
    {
        return blocks * static_cast<std::uint32_t>(AdpcmBlockSamples);
    }
};

std::array<std::uint8_t, AdpcmHeaderSize> adpcmHeader(const AdpcmInfo& info);
// Only accepts the files written here.
bool readAdpcmHeader(const std::uint8_t* data, std::size_t size, AdpcmInfo& info);
// Adds the samples of one block.
void decodeAdpcmBlock(const std::uint8_t* block, std::vector<std::int16_t>& samples);

// A recording kept in memory, already compressed.
class AdpcmClip {
public:
    explicit AdpcmClip(std::uint32_t sampleRate) : _sample_rate(sampleRate)
    {
    }

    void add(const std::int16_t* samples, std::size_t count);
    // Leaves out the last samples and those that do not fill a block.
    void finish(std::size_t unwanted_samples);

    AdpcmInfo info() const
    {
        return {_sample_rate, static_cast<std::uint32_t>(_blocks)};
    }
    // From 0. It stays valid as long as the clip.
    const std::uint8_t* block(std::size_t index) const
    {
        return _parts[index / BlocksPerPart].data() + index % BlocksPerPart * AdpcmBlockSize;
    }
    // Writes the whole file. Progress goes from 0 to 100.
    bool write(std::FILE* file, std::atomic<int>& progress) const;

private:
    // Small enough to be found in a fragmented memory.
    static constexpr std::size_t BlocksPerPart = 64;

    void encodeBlock();

    std::uint32_t _sample_rate;
    std::vector<std::vector<std::uint8_t>> _parts;
    std::array<std::int16_t, AdpcmBlockSamples> _pending{};
    std::size_t _pending_count = 0;
    std::size_t _blocks        = 0;
    int _step_index            = 0;
};

}  // namespace audio
