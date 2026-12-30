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
#include <esp_mac.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace {

constexpr char Tag[] = "HAL-LINK";
// The same on every device. No network decides it, because none is connected meanwhile.
constexpr std::uint8_t Channel         = 1;
constexpr std::uint32_t WaitingPackets = 16;

QueueHandle_t arrived = nullptr;
std::atomic<bool> running{false};

// Runs in the Wi-Fi task. What does not fit is lost, as with the radio.
void onPacket(const esp_now_recv_info_t* info, const std::uint8_t* data, int size)
{
    if (info == nullptr || data == nullptr || size <= 0 || size > static_cast<int>(LinkPacket::MaximumSize)) {
        return;
    }
    LinkPacket packet;
    std::copy_n(info->src_addr, packet.from.size(), packet.from.begin());
    std::copy_n(data, size, packet.data.begin());
    packet.size = static_cast<std::size_t>(size);
    xQueueSend(arrived, &packet, 0);
}

bool addPeer(const std::uint8_t* address)
{
    if (esp_now_is_peer_exist(address)) {
        return true;
    }
    esp_now_peer_info_t peer = {};
    std::copy_n(address, ESP_NOW_ETH_ALEN, peer.peer_addr);
    peer.channel = Channel;
    peer.ifidx   = WIFI_IF_STA;
    // Not encrypted: what travels are moves of a game, and nothing of what arrives gives access to the device.
    peer.encrypt = false;
    return esp_now_add_peer(&peer) == ESP_OK;
}

}  // namespace

namespace hal::internal {

bool linkIsRunning()
{
    return running;
}

}  // namespace hal::internal

bool Hal::startLink()
{
    if (running) {
        return true;
    }
    if (hal::internal::wifiScanIsRunning() || hal::internal::wifiJoinIsRunning() || hal::internal::bleIsRunning() ||
        !hal::internal::wifiInit()) {
        return false;
    }
    const WifiState state = getWifiState();
    if (state != WifiState::Off && state != WifiState::Failed) {
        return false;
    }
    if (arrived == nullptr) {
        arrived = xQueueCreate(WaitingPackets, sizeof(LinkPacket));
    }
    if (arrived == nullptr) {
        return false;
    }
    xQueueReset(arrived);
    running = true;
    // Without the pauses that save current: a packet would wait for them.
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || esp_wifi_start() != ESP_OK ||
        esp_wifi_set_ps(WIFI_PS_NONE) != ESP_OK || esp_wifi_set_channel(Channel, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
        esp_now_init() != ESP_OK || esp_now_register_recv_cb(onPacket) != ESP_OK) {
        ESP_LOGE(Tag, "cannot start the radio");
        stopLink();
        return false;
    }
    ESP_LOGI(Tag, "started, internal heap: free %u, largest block %u",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
    return true;
}

void Hal::stopLink()
{
    if (!running) {
        return;
    }
    esp_now_deinit();
    esp_wifi_stop();
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    if (arrived != nullptr) {
        // Nobody writes in it any more.
        vQueueDelete(arrived);
        arrived = nullptr;
    }
    running = false;
    ESP_LOGI(Tag, "stopped, internal heap: free %u, minimum %u",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
}

std::array<std::uint8_t, 6> Hal::linkAddress()
{
    std::array<std::uint8_t, 6> address{};
    esp_read_mac(address.data(), ESP_MAC_WIFI_STA);
    return address;
}

bool Hal::sendLink(const std::array<std::uint8_t, 6>& to, const std::uint8_t* data, std::size_t size)
{
    return running && addPeer(to.data()) && esp_now_send(to.data(), data, size) == ESP_OK;
}

bool Hal::receiveLink(LinkPacket& packet)
{
    return running && arrived != nullptr && xQueueReceive(arrived, &packet, 0) == pdTRUE;
}
