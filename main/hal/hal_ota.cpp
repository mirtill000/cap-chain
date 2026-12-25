/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"
#include "ota_public_key.h"
#include "ota_receiver.h"
#include "storage_migration.h"

#include <atomic>
#include <cstring>
#include <esp_app_desc.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mutex>

namespace {

using hal::internal::OtaPackageInfo;
using hal::internal::OtaResult;

constexpr char Tag[]                  = "HAL-OTA";
constexpr char PackageUrl[]           = "https://github.com/mirtill000/cap-chain/releases/latest/download/capitano.ota";
constexpr std::uint32_t TaskStackSize = 10240;
constexpr std::uint32_t HealthyAfterMs = 15000;

std::mutex status_mutex;
OtaStatus status;
OtaPackageInfo available;
std::atomic<bool> task_running{false};
std::atomic<bool> cancel_requested{false};
bool health_reported = false;

OtaError toError(OtaResult result)
{
    switch (result) {
        case OtaResult::NotFound:
            return OtaError::NotFound;
        case OtaResult::Signature:
            return OtaError::Signature;
        case OtaResult::Flash:
            return OtaError::Flash;
        default:
            return OtaError::Network;
    }
}

void setStatus(OtaState state, OtaError error = OtaError::None)
{
    std::lock_guard<std::mutex> lock(status_mutex);
    status.state = state;
    status.error = error;
}

void fail(OtaResult result)
{
    if (result == OtaResult::Cancelled) {
        setStatus(OtaState::Idle);
    } else {
        setStatus(OtaState::Failed, toError(result));
    }
}

void check()
{
    OtaPackageInfo info;
    const OtaResult result = hal::internal::fetchOtaInfo(PackageUrl, OtaPublicKey, cancel_requested, info);
    if (result != OtaResult::Ok) {
        fail(result);
        return;
    }
    std::lock_guard<std::mutex> lock(status_mutex);
    available      = info;
    status.version = hal::internal::formatOtaVersion(info.version);
    status.error   = OtaError::None;
    status.state   = info.version > hal::internal::parseOtaVersion(esp_app_get_description()->version)
                         ? OtaState::Available
                         : OtaState::UpToDate;
}

void install()
{
    OtaPackageInfo expected;
    {
        std::lock_guard<std::mutex> lock(status_mutex);
        expected = available;
    }
    const OtaResult result =
        hal::internal::installOta(PackageUrl, OtaPublicKey, cancel_requested, expected, [](int percent) {
            std::lock_guard<std::mutex> lock(status_mutex);
            status.progress = percent;
        });
    if (result == OtaResult::Ok) {
        setStatus(OtaState::Installed);
    } else {
        fail(result);
    }
}

template <void (*Work)()>
void taskEntry(void*)
{
    Work();
    task_running = false;
    vTaskDelete(nullptr);
}

bool startTask(TaskFunction_t entry, OtaState state)
{
    if (OtaPublicKey[0] == '\0') {
        setStatus(OtaState::Failed, OtaError::NoKey);
        return false;
    }
    if (task_running.exchange(true)) {
        return false;
    }
    cancel_requested = false;
    {
        std::lock_guard<std::mutex> lock(status_mutex);
        status.state    = state;
        status.error    = OtaError::None;
        status.progress = 0;
    }
    if (xTaskCreate(entry, "ota", TaskStackSize, nullptr, 2, nullptr) != pdPASS) {
        task_running = false;
        setStatus(OtaState::Failed, OtaError::Flash);
        return false;
    }
    return true;
}

}  // namespace

namespace hal::internal {

void otaUpdate(std::uint32_t now)
{
    if (health_reported || now < HealthyAfterMs) {
        return;
    }
    // The main loop has been running long enough: keep this version. A crash or a
    // reset before this point makes the bootloader return to the previous one.
    health_reported                  = true;
    const esp_partition_t* partition = esp_ota_get_running_partition();
    esp_ota_img_states_t state       = ESP_OTA_IMG_UNDEFINED;
    if (esp_ota_get_state_partition(partition, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
        const esp_err_t result = esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(Tag, "confirmed version %s: %s", esp_app_get_description()->version, esp_err_to_name(result));
    }
    ESP_LOGI(Tag, "running %s from %s, minimum free heap: internal %u, PSRAM %u", esp_app_get_description()->version,
             partition->label, static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)));
}

}  // namespace hal::internal

std::string Hal::otaCurrentVersion() const
{
    return esp_app_get_description()->version;
}

std::string Hal::otaPreviousVersion() const
{
    const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
    esp_app_desc_t description;
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    if (partition == nullptr || task_running || esp_ota_get_partition_description(partition, &description) != ESP_OK ||
        std::strcmp(description.project_name, esp_app_get_description()->project_name) != 0) {
        return {};
    }
    if (esp_ota_get_state_partition(partition, &state) == ESP_OK &&
        (state == ESP_OTA_IMG_INVALID || state == ESP_OTA_IMG_ABORTED)) {
        return {};
    }
    return description.version;
}

OtaStatus Hal::otaStatus() const
{
    std::lock_guard<std::mutex> lock(status_mutex);
    return status;
}

bool Hal::startOtaCheck()
{
    return startTask(&taskEntry<check>, OtaState::Checking);
}

bool Hal::startOtaInstall()
{
    // The update overwrites the V0.2 storage area: wait until its data has been copied.
    return otaStatus().state == OtaState::Available && !hal::internal::storageMigrationPending() &&
           startTask(&taskEntry<install>, OtaState::Installing);
}

void Hal::cancelOta()
{
    cancel_requested = true;
    if (!task_running) {
        setStatus(OtaState::Idle);
    }
}

bool Hal::restorePreviousVersion()
{
    // Checks the whole image, so an interrupted update cannot be selected.
    const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
    return !task_running && !otaPreviousVersion().empty() && esp_ota_set_boot_partition(partition) == ESP_OK;
}

void Hal::restart()
{
    esp_restart();
}
