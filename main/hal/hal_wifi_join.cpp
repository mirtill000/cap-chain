/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <ssid_manager.h>

namespace {

constexpr char Tag[]                  = "HAL-WIFI-JOIN";
constexpr std::uint32_t TaskStackSize = 4096;
constexpr std::uint32_t PollMs        = 50;
constexpr std::uint32_t StartMs       = 2000;
constexpr std::uint32_t AttemptMs     = 10000;
// Some routers refuse the first request and ask to come back after a second.
constexpr int Attempts               = 2;
constexpr std::uint32_t RetryDelayMs = 3000;

enum class Outcome : std::uint8_t {
    None,
    Connected,
    Disconnected,
};

std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::atomic<bool> started{false};
std::atomic<Outcome> outcome{Outcome::None};
std::atomic<int> reason{0};
std::atomic<WifiJoin> state{WifiJoin::Off};

// Not changed while the task runs.
std::string join_name;
std::string join_password;

void onEvent(void*, esp_event_base_t, std::int32_t event, void* data)
{
    if (event == WIFI_EVENT_STA_START) {
        started = true;
    } else if (event == WIFI_EVENT_STA_CONNECTED) {
        // Sent after the password has been accepted.
        outcome = Outcome::Connected;
    } else if (event == WIFI_EVENT_STA_DISCONNECTED) {
        reason  = static_cast<const wifi_event_sta_disconnected_t*>(data)->reason;
        outcome = Outcome::Disconnected;
    }
}

template <typename Condition>
bool waitFor(std::uint32_t milliseconds, Condition condition)
{
    for (std::uint32_t waited = 0; waited < milliseconds && !cancelled && !condition(); waited += PollMs) {
        vTaskDelay(pdMS_TO_TICKS(PollMs));
    }
    return !cancelled && condition();
}

WifiJoin failure()
{
    switch (reason.load()) {
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
            return WifiJoin::WrongPassword;
        case WIFI_REASON_NO_AP_FOUND:
            return WifiJoin::NotFound;
        default:
            return WifiJoin::Failed;
    }
}

WifiJoin join()
{
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || esp_wifi_start() != ESP_OK ||
        !waitFor(StartMs, []() { return started.load(); })) {
        ESP_LOGE(Tag, "cannot start the radio");
        return WifiJoin::Failed;
    }

    wifi_config_t config = {};
    std::copy(join_name.begin(), join_name.end(), config.sta.ssid);
    std::copy(join_password.begin(), join_password.end(), config.sta.password);
    config.sta.scan_method       = WIFI_ALL_CHANNEL_SCAN;
    config.sta.failure_retry_cnt = 1;
    const esp_err_t accepted     = esp_wifi_set_config(WIFI_IF_STA, &config);
    std::memset(config.sta.password, 0, sizeof(config.sta.password));
    if (accepted != ESP_OK) {
        return WifiJoin::Failed;
    }

    WifiJoin result = WifiJoin::Failed;
    for (int attempt = 0; attempt < Attempts && !cancelled; ++attempt) {
        if (attempt > 0) {
            waitFor(RetryDelayMs, []() { return false; });
        }
        outcome = Outcome::None;
        reason  = 0;
        if (cancelled || esp_wifi_connect() != ESP_OK) {
            continue;
        }
        waitFor(AttemptMs, []() { return outcome != Outcome::None; });
        if (outcome == Outcome::Connected) {
            return WifiJoin::Saved;
        }
        if (outcome == Outcome::None) {
            esp_wifi_disconnect();
        }
        result = failure();
        ESP_LOGW(Tag, "attempt %d failed, reason %d", attempt + 1, reason.load());
    }
    return result;
}

void joinTask(void*)
{
    esp_event_handler_instance_t handler = nullptr;
    WifiJoin result                      = WifiJoin::Failed;
    if (esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr, &handler) == ESP_OK) {
        result = join();
        esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, handler);
    }
    esp_wifi_disconnect();
    esp_wifi_stop();
    // The driver must not keep the password.
    wifi_config_t empty = {};
    esp_wifi_set_config(WIFI_IF_STA, &empty);
    state   = result;
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool hal::internal::wifiJoinIsRunning()
{
    return running;
}

bool Hal::startWifiJoin(const std::string& name, const std::string& password)
{
    if (running || name.empty() || name.size() > sizeof(wifi_sta_config_t::ssid) ||
        password.size() > sizeof(wifi_sta_config_t::password) || !hal::internal::wifiInit()) {
        return false;
    }
    const WifiState current = getWifiState();
    if (current != WifiState::Off && current != WifiState::Failed) {
        return false;
    }
    join_name     = name;
    join_password = password;
    cancelled     = false;
    started       = false;
    state         = WifiJoin::Trying;
    running       = true;
    if (xTaskCreate(joinTask, "wifi_join", TaskStackSize, nullptr, 3, nullptr) != pdPASS) {
        running = false;
        state   = WifiJoin::Off;
        return false;
    }
    return true;
}

WifiJoin Hal::wifiJoin()
{
    if (running) {
        return WifiJoin::Trying;
    }
    if (state == WifiJoin::Saved && !join_name.empty()) {
        SsidManager::GetInstance().AddSsid(join_name, join_password);
        join_name.clear();
        join_password.clear();
    }
    return state;
}

void Hal::stopWifiJoin()
{
    cancelled = true;
    while (running) {
        vTaskDelay(1);
    }
    join_name.clear();
    join_password.clear();
    state = WifiJoin::Off;
}

bool Hal::removeSavedWifi(const std::string& name)
{
    auto& manager     = SsidManager::GetInstance();
    const auto& items = manager.GetSsidList();
    const auto item =
        std::find_if(items.begin(), items.end(), [&name](const SsidItem& other) { return other.ssid == name; });
    if (item == items.end()) {
        return false;
    }
    manager.RemoveSsid(static_cast<int>(item - items.begin()));
    return true;
}
