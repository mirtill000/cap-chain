/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"
#include "storage_migration.h"

#include <apps/common/audio/audio.h>
#include <atomic>
#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_pm.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <memory>
#include <mooncake_log.h>
#include <string_view>

namespace {

constexpr std::string_view Tag = "HAL";
std::unique_ptr<Hal> hal_instance;
std::atomic<int> background_tasks{0};

bool isLeapYear(std::uint16_t year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

std::uint8_t daysInMonth(std::uint16_t year, std::uint8_t month)
{
    static constexpr std::uint8_t MonthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return MonthDays[month - 1];
}

}  // namespace

Hal& GetHAL()
{
    if (!hal_instance) {
        hal_instance = std::make_unique<Hal>();
    }
    return *hal_instance;
}

bool DateTime::isValid() const
{
    const std::uint8_t max_day = daysInMonth(year, month);
    return year >= 2000 && year <= 2099 && max_day != 0 && day >= 1 && day <= max_day && hour < 24 && minute < 60 &&
           second < 60 && weekday < 7;
}

// The rest of the device works without it: better than restarting for ever.
static void startOptional(const char* name, esp_err_t result)
{
    if (result != ESP_OK) {
        mclog::tagError(Tag, "{} unavailable: {}", name, esp_err_to_name(result));
    }
}

void Hal::init()
{
    mclog::tagInfo(Tag, "init");

    // The processor slows down whenever it waits. Below 80 MHz the clock of the buses would change too.
    const esp_pm_config_t frequency = {.max_freq_mhz = 240, .min_freq_mhz = 80, .light_sleep_enable = false};
    startOptional("lower frequency", esp_pm_configure(&frequency));

    ESP_ERROR_CHECK(hal::internal::powerInit());
    ESP_ERROR_CHECK(hal::internal::displayBlankBacklight());

    if (!loadDeviceSettings()) {
        mclog::tagWarn(Tag, "device settings unavailable, using defaults");
    }
    if (!setTimezone(_device_settings.timezone)) {
        mclog::tagWarn(Tag, "failed to apply timezone: {}", _device_settings.timezone);
    }
    if (!initFileSystem()) {
        mclog::tagWarn(Tag, "file system unavailable; storage-backed apps will be disabled");
    }

    ESP_ERROR_CHECK(hal::internal::buttonInit());
    startOptional("clock", hal::internal::rtcInit());
    startOptional("motion sensor", hal::internal::imuInit());
    startOptional("LED", hal::internal::rgbInit());
    startOptional("infrared", hal::internal::irInit());
    ESP_ERROR_CHECK(hal::internal::displayInit());

    _display_initialized = true;
    showBootSplash();
    if (_file_system_ready && hal::internal::storageMigrationPending()) {
        migrateOldStorage();
    }

    startOptional("audio", hal::internal::audioInit());
    hal::internal::checkupInit();
}

void Hal::delay(std::uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

std::uint32_t Hal::millis()
{
    return esp_timer_get_time() / 1000;
}

std::uint32_t Hal::randomU32()
{
    return esp_random();
}

bool hal::internal::backgroundIsBusy()
{
    return background_tasks > 0;
}

bool Hal::runInBackground(std::function<void()> work)
{
    constexpr std::uint32_t StackSize = 8192;
    ++background_tasks;
    auto* context    = new std::function<void()>(std::move(work));
    const auto entry = [](void* argument) {
        auto* function = static_cast<std::function<void()>*>(argument);
        (*function)();
        delete function;
        --background_tasks;
        vTaskDelete(nullptr);
    };
    if (xTaskCreate(entry, "background", StackSize, context, 2, nullptr) != pdPASS) {
        delete context;
        --background_tasks;
        return false;
    }
    return true;
}

void Hal::logMemory(const char* name)
{
    ESP_LOGI("HAL-MEMORY", "%s: internal free %u, largest %u, minimum %u, PSRAM free %u, minimum %u", name,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)));
}

void Hal::feedTheDog()
{
    const auto now = millis();
    updateDisplay(now);
    hal::internal::wifiUpdate(now);
    hal::internal::otaUpdate(now);
    hal::internal::timeSyncUpdate(now);
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
    updateDisplayFps();
#endif
    hal::internal::imuUpdate(now);
    // A picture that does not change needs no hurry. Longer would lose short presses.
    const bool idle =
        now - _busy_at >= IdleAfterMs && audio::quiet() && !hal::internal::audioIsCapturing() && !_ir_power_enabled;
    // Between two parts of a rest the pause is the sleep.
    vTaskDelay(pdMS_TO_TICKS(idle && !hal::internal::isResting() ? IdleCycleMs : 1));
}
