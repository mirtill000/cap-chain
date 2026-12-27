/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/audio/adpcm_clip.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace assistant {

// The body of a request with a recording inside: a WAV file of 16 kHz in base 64, made in small parts while it is
// sent, so that it never takes the memory of a whole file.
class SpokenRequest {
public:
    static constexpr std::uint32_t SampleRate = 16000;

    SpokenRequest(std::shared_ptr<const audio::AdpcmClip> clip, std::string before, std::string after);

    std::size_t size() const;
    // False when there is no more.
    bool next(std::string& part);

private:
    enum class Stage : std::uint8_t {
        Before,
        Sound,
        After,
        End,
    };

    std::uint32_t soundSize() const;
    void addHeader();
    void addSamples(std::size_t size);
    std::int16_t source(std::uint32_t index);

    std::shared_ptr<const audio::AdpcmClip> _clip;
    std::string _before;
    std::string _after;
    Stage _stage = Stage::Before;
    // Of the file, still to be encoded.
    std::vector<std::uint8_t> _bytes;
    std::uint32_t _samples = 0;
    std::uint32_t _made    = 0;
    // The block decoded last, and the last sample of the one before.
    std::vector<std::int16_t> _block;
    std::int16_t _last_sample = 0;
    std::uint32_t _block_index;
};

// Adds the text of the bytes, with the padding at the end.
void appendBase64(const std::uint8_t* bytes, std::size_t count, std::string& text);

}  // namespace assistant
