/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <algorithm>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <mutex>
#include <sdkconfig.h>
#include <utility>

#if !CONFIG_BT_NIMBLE_ENABLED
#error "sdkconfig was made before Bluetooth was added: delete sdkconfig and sdkconfig.capitano, then build again"
#endif

#include <host/ble_hs.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>

namespace {

constexpr char Tag[] = "HAL-BLE-SCAN";
// The controller only uses internal memory. What it leaves must be enough for the other tasks.
constexpr std::size_t MinimumFreeHeap  = 60 * 1024;
constexpr std::size_t MinimumFreeBlock = 16 * 1024;
constexpr std::size_t MaximumDevices   = 64;
constexpr std::uint32_t ForgetAfterMs  = 20'000;
// In units of 0.625 ms: listen for 50 ms out of every 100.
constexpr std::uint16_t ScanInterval = 160;
constexpr std::uint16_t ScanWindow   = 80;

struct Heard {
    BleDevice device;
    std::int64_t at = 0;
};

bool running = false;
std::mutex devices_mutex;
std::vector<Heard> heard;

void logHeap(const char* moment)
{
    ESP_LOGI(Tag, "%s, internal heap: free %u, largest block %u, minimum %u", moment,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
}

void addReport(const ble_gap_disc_desc& report)
{
    std::array<std::uint8_t, 6> address;
    std::reverse_copy(std::begin(report.addr.val), std::end(report.addr.val), address.begin());
    const bool is_public = report.addr.type == BLE_ADDR_PUBLIC || report.addr.type == BLE_ADDR_PUBLIC_ID;

    ble_hs_adv_fields fields = {};
    const bool parsed        = ble_hs_adv_parse_fields(&fields, report.data, report.length_data) == 0;

    const std::int64_t now = esp_timer_get_time();
    std::lock_guard<std::mutex> lock(devices_mutex);
    auto entry = std::find_if(heard.begin(), heard.end(),
                              [&address](const Heard& other) { return other.device.address == address; });
    if (entry == heard.end()) {
        if (heard.size() >= MaximumDevices) {
            entry  = std::min_element(heard.begin(), heard.end(),
                                      [](const Heard& a, const Heard& b) { return a.at < b.at; });
            *entry = {};
        } else {
            entry = heard.emplace(heard.end());
        }
        entry->device.address = address;
        // The two top bits of a random address are 11 when it does not change.
        entry->device.privateAddress = !is_public && (address[0] & 0xC0U) != 0xC0U;
        entry->device.rssi           = report.rssi;
    }
    auto& device = entry->device;
    entry->at    = now;
    device.connectable =
        report.event_type == BLE_HCI_ADV_RPT_EVTYPE_ADV_IND || report.event_type == BLE_HCI_ADV_RPT_EVTYPE_DIR_IND;
    // 127 means that the power is not known. Single packets vary a lot.
    if (report.rssi != 127) {
        device.rssi = (device.rssi * 3 + report.rssi) / 4;
    }
    if (parsed && fields.name != nullptr && fields.name_len > 0) {
        device.name.assign(reinterpret_cast<const char*>(fields.name), fields.name_len);
    }
    if (parsed && fields.mfg_data != nullptr && fields.mfg_data_len >= 2) {
        device.company = fields.mfg_data[0] | (fields.mfg_data[1] << 8U);
    }
}

int onGapEvent(ble_gap_event* event, void*)
{
    if (event->type == BLE_GAP_EVENT_DISC) {
        addReport(event->disc);
    }
    return 0;
}

void onSync()
{
    ble_gap_disc_params params = {};
    params.itvl                = ScanInterval;
    params.window              = ScanWindow;
    params.passive             = 1;
    const int result           = ble_gap_disc(BLE_OWN_ADDR_PUBLIC, BLE_HS_FOREVER, &params, onGapEvent, nullptr);
    if (result != 0) {
        ESP_LOGE(Tag, "cannot listen: %d", result);
    }
}

void hostTask(void*)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

}  // namespace

BleScanStart Hal::startBleScan()
{
    if (running) {
        return BleScanStart::Started;
    }
    if (!hal::internal::wifiRelease()) {
        return BleScanStart::RadioBusy;
    }
    logHeap("before");
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) < MinimumFreeHeap ||
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < MinimumFreeBlock) {
        ESP_LOGE(Tag, "not enough internal memory for Bluetooth");
        return BleScanStart::NoMemory;
    }
    if (nimble_port_init() != ESP_OK) {
        return BleScanStart::Failed;
    }
    ble_hs_cfg.sync_cb = onSync;
    nimble_port_freertos_init(hostTask);
    running = true;
    logHeap("started");
    return BleScanStart::Started;
}

void Hal::stopBleScan()
{
    if (!running) {
        return;
    }
    // Stopping the host also ends the scan.
    if (nimble_port_stop() != 0) {
        ESP_LOGE(Tag, "cannot stop the host");
        return;
    }
    if (nimble_port_deinit() != ESP_OK) {
        ESP_LOGE(Tag, "cannot turn Bluetooth off");
    }
    running = false;
    {
        std::lock_guard<std::mutex> lock(devices_mutex);
        std::vector<Heard>().swap(heard);
    }
    logHeap("stopped");
}

std::vector<BleDevice> Hal::bleDevices()
{
    const std::int64_t now = esp_timer_get_time();
    std::lock_guard<std::mutex> lock(devices_mutex);
    heard.erase(std::remove_if(heard.begin(), heard.end(),
                               [now](const Heard& entry) { return now - entry.at > ForgetAfterMs * 1000LL; }),
                heard.end());
    std::vector<BleDevice> devices;
    devices.reserve(heard.size());
    for (const auto& entry : heard) {
        devices.push_back(entry.device);
        devices.back().ageMs = static_cast<std::uint32_t>((now - entry.at) / 1000);
    }
    return devices;
}
