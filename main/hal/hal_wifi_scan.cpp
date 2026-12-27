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
#include <ssid_manager.h>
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
// Extra time on each channel to count disconnection frames.
constexpr std::uint32_t GuardMs = 300;
// First byte of the frame header: management type with the subtypes 10 and 12.
constexpr std::uint8_t DisassociationFrame   = 0xA0;
constexpr std::uint8_t DeauthenticationFrame = 0xC0;

std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::mutex result_mutex;
std::vector<WifiNetwork> result;
bool result_ready = false;

// Not changed while the task runs.
bool guarding = false;
std::atomic<int> disconnections{0};
int result_disconnections = 0;
int result_channel        = 0;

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

// Runs in the Wi-Fi task. Only the first byte of the header is read, and nothing is kept.
void onFrame(void* buffer, wifi_promiscuous_pkt_type_t type)
{
    if (type != WIFI_PKT_MGMT) {
        return;
    }
    const std::uint8_t kind = static_cast<const wifi_promiscuous_pkt_t*>(buffer)->payload[0];
    if (kind == DisassociationFrame || kind == DeauthenticationFrame) {
        ++disconnections;
    }
}

int countDisconnections(std::uint8_t channel)
{
    disconnections = 0;
    if (esp_wifi_set_promiscuous(true) != ESP_OK) {
        return 0;
    }
    if (esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE) == ESP_OK) {
        for (std::uint32_t waited = 0; waited < GuardMs && !cancelled; waited += 20) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
    esp_wifi_set_promiscuous(false);
    return disconnections;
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
        if (success && guarding) {
            wifi_promiscuous_filter_t filter = {};
            filter.filter_mask               = WIFI_PROMIS_FILTER_MASK_MGMT;
            success =
                esp_wifi_set_promiscuous_filter(&filter) == ESP_OK && esp_wifi_set_promiscuous_rx_cb(onFrame) == ESP_OK;
        }
        while (success && !cancelled) {
            networks.clear();
            int counted = 0;
            int most    = 0;
            int busiest = 0;
            for (std::uint8_t channel = 1; channel <= LastChannel && !cancelled; ++channel) {
                if (!scanChannel(channel, records, networks)) {
                    ESP_LOGW(Tag, "channel %u skipped", static_cast<unsigned>(channel));
                    vTaskDelay(pdMS_TO_TICKS(20));
                }
                if (guarding && !cancelled) {
                    const int count = countDisconnections(channel);
                    counted += count;
                    if (count > most) {
                        most    = count;
                        busiest = channel;
                    }
                }
            }
            if (!cancelled) {
                std::lock_guard<std::mutex> lock(result_mutex);
                result_disconnections = counted;
                result_channel        = busiest;
                result                = networks;
                result_ready          = true;
            }
            for (std::uint32_t waited = 0; waited < SweepPauseMs && !cancelled; waited += 20) {
                vTaskDelay(pdMS_TO_TICKS(20));
            }
        }
        if (guarding) {
            esp_wifi_set_promiscuous_rx_cb(nullptr);
        }
        esp_wifi_stop();
    }
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool hal::internal::wifiScanIsRunning()
{
    return running;
}

namespace {

bool startListening(bool guard)
{
    if (running) {
        return guarding == guard;
    }
    if (!hal::internal::wifiInit()) {
        return false;
    }
    const WifiState state = GetHAL().getWifiState();
    if (state != WifiState::Off && state != WifiState::Failed) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(result_mutex);
        result_ready = false;
    }
    guarding  = guard;
    cancelled = false;
    running   = true;
    if (xTaskCreate(scanTask, "wifi_scan", TaskStackSize, nullptr, 3, nullptr) != pdPASS) {
        running = false;
        return false;
    }
    return true;
}

}  // namespace

bool Hal::startWifiScan()
{
    return startListening(false);
}

bool Hal::startWifiGuard()
{
    return startListening(true);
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

bool Hal::takeWifiGuard(WifiGuardReport& report)
{
    if (!takeWifiScan(report.networks)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(result_mutex);
    report.disconnections = result_disconnections;
    report.busiestChannel = result_channel;
    return true;
}

std::vector<std::string> Hal::savedWifiNames() const
{
    std::vector<std::string> names;
    for (const auto& item : SsidManager::GetInstance().GetSsidList()) {
        names.push_back(item.ssid);
    }
    return names;
}
