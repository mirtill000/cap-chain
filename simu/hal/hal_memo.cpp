/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>

// Records an invented melody. CHAIN_CAPTAIN_SIMU_MEMO=failed cannot record, =broken loses the microphone after
// three seconds.

namespace {

constexpr std::uint32_t LongestS = 5 * 60;
constexpr std::uint32_t BrokenMs = 3000;

std::shared_ptr<audio::AdpcmClip> clip;
std::uint32_t started_at = 0;

bool mode(std::string_view name)
{
    const char* value = std::getenv("CHAIN_CAPTAIN_SIMU_MEMO");
    return value != nullptr && name == value;
}

}  // namespace

bool Hal::startMemoCapture()
{
    if (clip != nullptr || mode("failed")) {
        return false;
    }
    clip       = std::make_shared<audio::AdpcmClip>(_audio_sample_rate);
    started_at = millis();
    return true;
}

MemoCapture Hal::memoCapture() const
{
    MemoCapture capture;
    capture.maximumSeconds  = LongestS;
    const std::uint32_t now = GetHAL().millis() - started_at;
    capture.failed          = mode("broken") && now >= BrokenMs;
    capture.seconds         = std::min(now / 1000, LongestS);
    capture.running         = clip != nullptr && !capture.failed && capture.seconds < LongestS;
    for (std::size_t point = 0; point < capture.waveform.size(); ++point) {
        const float wave        = std::sin(static_cast<float>(now) * 0.006F + static_cast<float>(point) * 1.7F);
        capture.waveform[point] = static_cast<std::uint8_t>(130.0F + 110.0F * wave);
    }
    return capture;
}

std::shared_ptr<audio::AdpcmClip> Hal::finishMemoCapture()
{
    if (clip == nullptr) {
        return nullptr;
    }
    const std::uint32_t count =
        std::min(millis() - started_at, mode("broken") ? BrokenMs : LongestS * 1000) * (_audio_sample_rate / 1000);
    float phase = 0.0F;
    for (std::uint32_t index = 0; index < count; ++index) {
        phase += 0.05F + 0.025F * static_cast<float>(index / 8000 % 4);
        const auto sample = static_cast<std::int16_t>(std::sin(phase) * 5000.0F);
        clip->add(&sample, 1);
    }
    clip->finish(0);
    auto finished = std::exchange(clip, nullptr);
    return finished->info().blocks > 0 ? finished : nullptr;
}
