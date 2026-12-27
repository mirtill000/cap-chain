/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "neighbour.h"

#include <esp_netif.h>
#include <lwip/inet.h>

namespace {

constexpr std::uint32_t MaximumMask = 0xFFFFFF00U;

}  // namespace

namespace neighbour {

std::uint32_t hostOrder(const std::array<std::uint8_t, 4>& address)
{
    return static_cast<std::uint32_t>(address[0]) << 24U | static_cast<std::uint32_t>(address[1]) << 16U |
           static_cast<std::uint32_t>(address[2]) << 8U | address[3];
}

bool contains(std::uint32_t address)
{
    esp_netif_t* station    = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t own = {};
    if (station == nullptr || esp_netif_get_ip_info(station, &own) != ESP_OK || own.ip.addr == 0) {
        return false;
    }
    const std::uint32_t mask = lwip_ntohl(own.netmask.addr) | MaximumMask;
    return (address & mask) == (lwip_ntohl(own.ip.addr) & mask);
}

}  // namespace neighbour
