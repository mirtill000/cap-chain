/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "note_sound.h"

#include <apps/common/audio/adpcm_clip.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <hal/hal.h>
#include <memory>
#include <string>

namespace {

constexpr char Folder[] = "notes";

struct Close {
    void operator()(std::FILE* file) const
    {
        std::fclose(file);
    }
};
using File = std::unique_ptr<std::FILE, Close>;

std::string pathOf(int note)
{
    return GetHAL().fileSystemPath(std::string(Folder) + "/NOTE" + std::to_string(note + 1) + ".WAV");
}

}  // namespace

namespace alarms {

bool saveNote(int note, std::uint32_t sampleRate)
{
    const auto slot             = static_cast<std::size_t>(note);
    const std::string temporary = GetHAL().fileSystemPath(std::string(Folder) + "/SAVE.TMP");
    audio::AdpcmClip clip(sampleRate);
    std::vector<std::int16_t> samples(audio::AdpcmBlockSamples);
    std::size_t total = 0;
    while (const std::size_t count = GetHAL().readRecorderClip(slot, total, samples.data(), samples.size())) {
        clip.add(samples.data(), count);
        total += count;
    }
    if (total == 0 || temporary.empty() || !GetHAL().ensureFileSystemDirectory(Folder)) {
        return false;
    }
    // Fills the last block.
    samples.assign(audio::AdpcmBlockSamples - 1, 0);
    clip.add(samples.data(), samples.size());
    clip.finish(0);
    std::atomic<int> progress{0};
    std::FILE* file    = std::fopen(temporary.c_str(), "wb");
    const bool written = file != nullptr && clip.write(file, progress);
    // Closing writes the last part.
    const bool closed      = file != nullptr && std::fclose(file) == 0;
    const std::string path = pathOf(note);
    if (written && closed) {
        std::remove(path.c_str());
        if (std::rename(temporary.c_str(), path.c_str()) == 0) {
            return true;
        }
    }
    std::remove(temporary.c_str());
    return false;
}

bool loadNote(int note, std::uint32_t first_block, std::vector<std::int16_t>& samples)
{
    const File file(std::fopen(pathOf(note).c_str(), "rb"));
    std::array<std::uint8_t, audio::AdpcmHeaderSize> header{};
    audio::AdpcmInfo info;
    if (file == nullptr || std::fread(header.data(), 1, header.size(), file.get()) != header.size() ||
        !audio::readAdpcmHeader(header.data(), header.size(), info) ||
        info.sampleRate != GetHAL().getAudioSampleRate() || first_block >= info.blocks ||
        std::fseek(file.get(), static_cast<long>(audio::AdpcmHeaderSize + first_block * audio::AdpcmBlockSize),
                   SEEK_SET) != 0) {
        return false;
    }
    samples.reserve(NoteBlocks * audio::AdpcmBlockSamples);
    std::array<std::uint8_t, audio::AdpcmBlockSize> block{};
    for (std::uint32_t count = 0;
         count < NoteBlocks && std::fread(block.data(), 1, block.size(), file.get()) == block.size(); ++count) {
        audio::decodeAdpcmBlock(block.data(), samples);
    }
    return !samples.empty();
}

}  // namespace alarms
