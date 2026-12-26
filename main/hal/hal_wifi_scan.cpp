/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <algorithm>
#include <atomic>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mutex>
#include <utility>

namespace {

constexpr char Tag[]                      = "HAL-WIFI-SCAN";
constexpr std::uint8_t LastChannel        = 13;
constexpr std::uint16_t RecordsPerChannel = 24;
// A little more than the usual beacon interval of 102.4 ms.
constexpr std::uint32_t ListenMs      = 120;
constexpr std::uint32_t SweepPauseMs  = 500;
constexpr std::uint32_t TaskStackSize = 4096;

std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::mutex result_mutex;
std::vector<WifiNetwork> result;
bool result_ready = false;

WifiSecurity toSecurity(wifi_auth_mode_t mode)
{
    switch (mode) {
        case WIFI_AUTH_OPEN:
            return WifiSecurity::Open;
        case WIFI_AUTH_WEP:
            return WifiSecurity::Wep;
        case WIFI_AUTH_WPA_PSK:
            return WifiSecurity::Wpa;
        case WIFI_AUTH_WPA2_PSK:
        case WIFI_AUTH_WPA_WPA2_PSK:
            return WifiSecurity::Wpa2;
        case WIFI_AUTH_WPA3_PSK:
        case WIFI_AUTH_WPA2_WPA3_PSK:
        case WIFI_AUTH_WPA3_EXT_PSK:
        case WIFI_AUTH_WPA3_EXT_PSK_MIXED_MODE:
            return WifiSecurity::Wpa3;
        case WIFI_AUTH_WPA2_ENTERPRISE:
        case WIFI_AUTH_WPA3_ENTERPRISE:
        case WIFI_AUTH_WPA2_WPA3_ENTERPRISE:
        case WIFI_AUTH_WPA3_ENT_192:
        case WIFI_AUTH_WPA_ENTERPRISE:
            return WifiSecurity::Enterprise;
        default:
            return WifiSecurity::Other;
    }
}

bool scanChannel(std::uint8_t channel, std::vector<wifi_ap_record_t>& records, std::vector<WifiNetwork>& networks)
{
    wifi_scan_config_t config = {};
    config.channel            = channel;
    config.show_hidden        = true;
    config.scan_type          = WIFI_SCAN_TYPE_PASSIVE;
    config.scan_time.passive  = ListenMs;
    if (esp_wifi_scan_start(&config, true) != ESP_OK) {
        return false;
    }

    std::uint16_t count = RecordsPerChannel;
    if (esp_wifi_scan_get_ap_records(&count, records.data()) != ESP_OK) {
        esp_wifi_clear_ap_list();
        return false;
    }
    for (std::uint16_t index = 0; index < count; ++index) {
        const auto& record = records[index];
        WifiNetwork network;
        network.ssid = reinterpret_cast<const char*>(record.ssid);
        std::copy(std::begin(record.bssid), std::end(record.bssid), network.bssid.begin());
        network.rssi     = record.rssi;
        network.channel  = record.primary;
        network.security = toSecurity(record.authmode);

        // A beacon can be received on the neighbouring channels too.
        const auto known = std::find_if(networks.begin(), networks.end(),
                                        [&network](const WifiNetwork& other) { return other.bssid == network.bssid; });
        if (known == networks.end()) {
            networks.push_back(std::move(network));
        } else if (network.rssi > known->rssi) {
            *known = std::move(network);
        }
    }
    return true;
}

void scanTask(void*)
{
    {
        std::vector<wifi_ap_record_t> records(RecordsPerChannel);
        std::vector<WifiNetwork> networks;
        bool success = esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK;
        if (!success) {
            ESP_LOGE(Tag, "cannot start the radio");
        }
        while (success && !cancelled) {
            networks.clear();
            for (std::uint8_t channel = 1; channel <= LastChannel && !cancelled; ++channel) {
                if (!scanChannel(channel, records, networks)) {
                    ESP_LOGW(Tag, "channel %u skipped", static_cast<unsigned>(channel));
                    vTaskDelay(pdMS_TO_TICKS(20));
                }
            }
            if (!cancelled) {
                std::lock_guard<std::mutex> lock(result_mutex);
                result       = networks;
                result_ready = true;
            }
            for (std::uint32_t waited = 0; waited < SweepPauseMs && !cancelled; waited += 20) {
                vTaskDelay(pdMS_TO_TICKS(20));
            }
        }
        esp_wifi_stop();
    }
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool Hal::startWifiScan()
{
    if (running) {
        return true;
    }
    if (!hal::internal::wifiInit()) {
        return false;
    }
    const WifiState state = getWifiState();
    if (state != WifiState::Off && state != WifiState::Failed) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(result_mutex);
        result_ready = false;
    }
    cancelled = false;
    running   = true;
    if (xTaskCreate(scanTask, "wifi_scan", TaskStackSize, nullptr, 3, nullptr) != pdPASS) {
        running = false;
        return false;
    }
    return true;
}

void Hal::stopWifiScan()
{
    if (!running) {
        return;
    }
    cancelled = true;
    // At most the rest of one channel.
    while (running) {
        vTaskDelay(1);
    }
    {
        std::lock_guard<std::mutex> lock(result_mutex);
        std::vector<WifiNetwork>().swap(result);
        result_ready = false;
    }
    ESP_LOGI(Tag, "stopped, internal heap: free %u, largest block %u, minimum %u",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
}

bool Hal::takeWifiScan(std::vector<WifiNetwork>& networks)
{
    std::lock_guard<std::mutex> lock(result_mutex);
    if (!result_ready) {
        return false;
    }
    networks     = std::move(result);
    result_ready = false;
    return true;
}
