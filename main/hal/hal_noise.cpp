/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"
#include "sound_meter.h"

#include <apps/common/audio/audio.h>
#include <algorithm>
#include <atomic>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mutex>
#include <vector>

namespace {

constexpr char Tag[]             = "HAL-NOISE";
constexpr std::size_t ChunkCount = 256;
// The microphone takes some time to settle.
constexpr std::uint32_t SettleMs = 300;

SoundMeter meter;
std::atomic<bool> running{false};
std::atomic<bool> stopping{false};
std::atomic<bool> measured{false};
std::atomic<float> level{SoundMeter::Silence};
bool started = false;

// A ring with the last samples, only while it listens.
constexpr std::size_t HeardCount = 2048;
std::mutex heard_mutex;
std::vector<std::int16_t> heard;
std::size_t heard_next  = 0;
std::size_t heard_total = 0;

void keep(const std::int16_t* samples, std::size_t count)
{
    const std::lock_guard lock(heard_mutex);
    for (std::size_t index = 0; index < count; ++index) {
        heard[heard_next] = samples[index];
        heard_next        = (heard_next + 1) % heard.size();
    }
    heard_total = std::min(heard_total + count, heard.size());
}

void meterTask(void*)
{
    std::array<std::int16_t, ChunkCount> samples{};
    std::uint32_t skipped = GetHAL().getAudioSampleRate() * SettleMs / 1000;
    while (!stopping) {
        if (!GetHAL().audioRead(samples.data(), samples.size())) {
            ESP_LOGE(Tag, "microphone read failed");
            measured = false;
            break;
        }
        if (skipped > 0) {
            skipped -= std::min<std::uint32_t>(skipped, samples.size());
            continue;
        }
        keep(samples.data(), samples.size());
        meter.process(samples.data(), samples.size());
        level    = meter.decibels();
        measured = true;
    }
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool Hal::startSoundMeter()
{
    if (started || !hal::internal::audioIsReady()) {
        return false;
    }
    audio::stop();
    audio::stop_pcm();
    if (!hal::internal::audioSetCapturePath(true)) {
        ESP_LOGE(Tag, "cannot use the microphone");
        hal::internal::audioSetCapturePath(false);
        return false;
    }
    meter.reset(_audio_sample_rate);
    heard.assign(HeardCount, 0);
    heard_next  = 0;
    heard_total = 0;
    measured    = false;
    stopping    = false;
    running     = true;
    if (xTaskCreate(meterTask, "sound_meter", 4 * 1024, nullptr, 5, nullptr) != pdPASS) {
        running = false;
        hal::internal::audioSetCapturePath(false);
        return false;
    }
    started = true;
    return true;
}

void Hal::stopSoundMeter()
{
    if (!started) {
        return;
    }
    stopping = true;
    // At most one chunk.
    while (running) {
        vTaskDelay(1);
    }
    started  = false;
    measured = false;
    std::vector<std::int16_t>().swap(heard);
    if (!hal::internal::audioSetCapturePath(false)) {
        ESP_LOGE(Tag, "cannot turn the speaker on again");
    }
}

bool Hal::soundLevel(float& decibels) const
{
    decibels = level;
    return measured;
}

bool Hal::recentSound(std::int16_t* samples, std::size_t count) const
{
    const std::lock_guard lock(heard_mutex);
    if (!measured || count > heard_total) {
        return false;
    }
    const std::size_t from = (heard_next + heard.size() - count) % heard.size();
    for (std::size_t index = 0; index < count; ++index) {
        samples[index] = heard[(from + index) % heard.size()];
    }
    return true;
}
