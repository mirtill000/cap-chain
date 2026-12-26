/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"
#include "voice_processor.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <cstdlib>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mutex>
#include <utility>

namespace {

constexpr char Tag[]              = "HAL-MEMO";
constexpr std::size_t ChunkCount  = 512;
constexpr std::uint32_t LongestS  = 5 * 60;
constexpr std::uint32_t ShortestS = 5;
// Sound of the button, at both ends.
constexpr std::uint32_t TrimStartMs = 160;
constexpr std::uint32_t TrimEndMs   = 160;
// Left to the display, to Wi-Fi and to the other apps.
constexpr std::size_t MemoryReserve  = 1024 * 1024;
constexpr std::size_t StorageReserve = 128 * 1024;

std::shared_ptr<audio::AdpcmClip> clip;
VoiceProcessor processor;
std::mutex state_mutex;
MemoCapture state;
std::atomic<bool> running{false};
std::atomic<bool> stopping{false};
std::atomic<bool> failed{false};

void captureTask(void*)
{
    std::array<std::int16_t, ChunkCount> samples{};
    const std::uint32_t rate  = GetHAL().getAudioSampleRate();
    const std::uint32_t limit = state.maximumSeconds * rate;
    std::uint32_t skipped     = rate * TrimStartMs / 1000;
    std::uint32_t total       = 0;
    const auto started        = esp_timer_get_time();
    while (!stopping && total < limit) {
        if (!GetHAL().audioRead(samples.data(), samples.size())) {
            ESP_LOGE(Tag, "microphone read failed");
            failed = true;
            break;
        }
        processor.process(samples.data(), samples.size());
        total += samples.size();
        if (skipped > 0) {
            skipped -= std::min<std::uint32_t>(skipped, samples.size());
            continue;
        }
        clip->add(samples.data(), samples.size());

        std::lock_guard<std::mutex> lock(state_mutex);
        state.seconds            = total / rate;
        const std::size_t points = state.waveform.size();
        for (std::size_t point = 0; point < points; ++point) {
            int peak = 0;
            for (std::size_t index = point * ChunkCount / points; index < (point + 1) * ChunkCount / points; ++index) {
                peak = std::max(peak, std::abs(static_cast<int>(samples[index])));
            }
            state.waveform[point] = static_cast<std::uint8_t>(std::min(peak, 8192) * 255 / 8192);
        }
    }
    // The two times differ when samples were lost.
    ESP_LOGI(Tag, "recorded %lu ms of sound in %lu ms",
             static_cast<unsigned long>(static_cast<std::uint64_t>(total) * 1000 / rate),
             static_cast<unsigned long>((esp_timer_get_time() - started) / 1000));
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool Hal::startMemoCapture()
{
    if (running || clip != nullptr || !hal::internal::audioIsReady()) {
        return false;
    }
    const std::size_t memory  = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    const std::size_t storage = fileSystemFreeSpace();
    const std::size_t room    = std::min(memory > MemoryReserve ? memory - MemoryReserve : 0,
                                      storage > StorageReserve ? storage - StorageReserve : 0);
    const auto seconds = static_cast<std::uint32_t>(
        std::min<std::size_t>(room / audio::AdpcmBlockSize * audio::AdpcmBlockSamples / _audio_sample_rate, LongestS));
    ESP_LOGI(Tag, "PSRAM free %u, storage free %u: %lu seconds", static_cast<unsigned>(memory),
             static_cast<unsigned>(storage), static_cast<unsigned long>(seconds));
    if (seconds < ShortestS) {
        return false;
    }

    audio::stop();
    audio::stop_pcm();
    std::array<std::int16_t, ChunkCount> old{};
    if (!hal::internal::audioSetCapturePath(true) || !audioRead(old.data(), old.size()) ||
        !audioRead(old.data(), old.size())) {
        ESP_LOGE(Tag, "cannot use the microphone");
        hal::internal::audioSetCapturePath(false);
        return false;
    }
    clip = std::make_shared<audio::AdpcmClip>(_audio_sample_rate);
    processor.reset(_audio_sample_rate);
    state                = {};
    state.maximumSeconds = seconds;
    stopping             = false;
    failed               = false;
    running              = true;
    if (xTaskCreate(captureTask, "memo_capture", 5 * 1024, nullptr, 5, nullptr) != pdPASS) {
        running = false;
        clip.reset();
        hal::internal::audioSetCapturePath(false);
        return false;
    }
    return true;
}

MemoCapture Hal::memoCapture() const
{
    std::lock_guard<std::mutex> lock(state_mutex);
    MemoCapture result = state;
    result.running     = running;
    result.failed      = failed;
    return result;
}

std::shared_ptr<audio::AdpcmClip> Hal::finishMemoCapture()
{
    if (clip == nullptr) {
        return nullptr;
    }
    stopping = true;
    // At most one chunk.
    while (running) {
        vTaskDelay(1);
    }
    if (!hal::internal::audioSetCapturePath(false)) {
        ESP_LOGE(Tag, "cannot turn the speaker on again");
    }
    auto finished = std::exchange(clip, nullptr);
    finished->finish(static_cast<std::size_t>(_audio_sample_rate) * TrimEndMs / 1000);
    // After an error of the microphone the sound recorded until then is kept.
    return finished->info().blocks > 0 ? finished : nullptr;
}
