/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <sdkconfig.h>

#if !CONFIG_BT_NIMBLE_ENABLED || !CONFIG_BT_NIMBLE_ROLE_PERIPHERAL
#error \
    "sdkconfig was made before the Bluetooth remote was added: delete sdkconfig and sdkconfig.capitano, then build again"
#endif

#include <host/ble_hs.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>

namespace {

constexpr char Tag[] = "HAL-BLE";
// The controller only uses internal memory. What it leaves must be enough for the other tasks.
constexpr std::size_t MinimumFreeHeap  = 60 * 1024;
constexpr std::size_t MinimumFreeBlock = 16 * 1024;

bool running = false;

void logHeap(const char* moment)
{
    ESP_LOGI(Tag, "%s, internal heap: free %u, largest block %u, minimum %u", moment,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
}

void hostTask(void*)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

}  // namespace

namespace hal::internal {

BleStart bleStart(void (*onReady)(), bool (*prepare)())
{
    if (running || !wifiRelease()) {
        return BleStart::RadioBusy;
    }
    logHeap("before");
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) < MinimumFreeHeap ||
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < MinimumFreeBlock) {
        ESP_LOGE(Tag, "not enough internal memory for Bluetooth");
        return BleStart::NoMemory;
    }
    if (nimble_port_init() != ESP_OK) {
        return BleStart::Failed;
    }
    ble_hs_cfg.sync_cb = onReady;
    if (prepare != nullptr && !prepare()) {
        nimble_port_deinit();
        return BleStart::Failed;
    }
    nimble_port_freertos_init(hostTask);
    running = true;
    logHeap("started");
    return BleStart::Started;
}

bool bleIsRunning()
{
    return running;
}

void bleStop()
{
    if (!running) {
        return;
    }
    // Stopping the host also ends scans, advertising and connections.
    if (nimble_port_stop() != 0) {
        ESP_LOGE(Tag, "cannot stop the host");
        return;
    }
    if (nimble_port_deinit() != ESP_OK) {
        ESP_LOGE(Tag, "cannot turn Bluetooth off");
    }
    running = false;
    logHeap("stopped");
}

}  // namespace hal::internal
