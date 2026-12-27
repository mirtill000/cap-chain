/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include "neighbour.h"
#include "service_talk.h"

#include <atomic>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <memory>
#include <mutex>
#include <utility>

namespace {

constexpr char Tag[]                  = "HAL-SERVICES";
constexpr std::uint32_t TaskStackSize = 8192;
constexpr std::size_t MaximumServices = 32;

struct Work {
    std::uint32_t address = 0;
    std::vector<ServiceRequest> requests;
};

std::mutex answers_mutex;
std::vector<ServiceAnswer> answers;
std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::atomic<int> progress{0};

void askTask(void* argument)
{
    {
        const std::unique_ptr<Work> work(static_cast<Work*>(argument));
        for (std::size_t index = 0; index < work->requests.size() && !cancelled; ++index) {
            auto answer = service_talk::ask(work->address, work->requests[index], cancelled);
            {
                std::lock_guard<std::mutex> lock(answers_mutex);
                answers.push_back(std::move(answer));
            }
            progress = static_cast<int>((index + 1) * 100 / work->requests.size());
        }
        // Never what was found, nor where.
        ESP_LOGI(Tag, "%u services asked, stack left %u, internal heap minimum %u",
                 static_cast<unsigned>(work->requests.size()),
                 static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
                 static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
    }
    progress = 100;
    running  = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool Hal::startServiceCheck(const std::array<std::uint8_t, 4>& address, std::vector<ServiceRequest> requests)
{
    const std::uint32_t target = neighbour::hostOrder(address);
    if (running || requests.empty() || !isWifiConnected() || !neighbour::contains(target)) {
        return false;
    }
    if (requests.size() > MaximumServices) {
        requests.resize(MaximumServices);
    }
    {
        std::lock_guard<std::mutex> lock(answers_mutex);
        answers.clear();
    }
    cancelled = false;
    progress  = 0;
    running   = true;
    auto work = std::make_unique<Work>(Work{target, std::move(requests)});
    if (xTaskCreate(askTask, "services", TaskStackSize, work.get(), 3, nullptr) != pdPASS) {
        running = false;
        return false;
    }
    // The task deletes it.
    static_cast<void>(work.release());
    return true;
}

void Hal::stopServiceCheck()
{
    cancelled = true;
    // At most one wait, or one step of the encryption.
    while (running) {
        vTaskDelay(1);
    }
    std::lock_guard<std::mutex> lock(answers_mutex);
    std::vector<ServiceAnswer>().swap(answers);
}

int Hal::serviceCheckProgress() const
{
    return progress;
}

std::vector<ServiceAnswer> Hal::serviceAnswers() const
{
    std::lock_guard<std::mutex> lock(answers_mutex);
    return answers;
}
