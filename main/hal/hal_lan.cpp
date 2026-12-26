/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "mdns_message.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/etharp.h>
#include <lwip/sockets.h>
#include <mutex>
#include <utility>

namespace {

constexpr char Tag[]                    = "HAL-LAN";
constexpr std::uint32_t TaskStackSize   = 6144;
constexpr int Rounds                    = 2;
constexpr std::uint32_t RequestsPerStep = 8;
constexpr int StepMs                    = 100;
// Sleeping phones answer late.
constexpr int LastAnswersMs         = 800;
constexpr std::uint32_t MaximumMask = 0xFFFFFF00U;
constexpr std::uint16_t MdnsPort    = 5353;
constexpr std::size_t PacketSize    = 1500;

struct Found {
    LanDevice device;
    mdns::Description description;
};

std::mutex devices_mutex;
std::vector<Found> devices;
std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::atomic<int> progress{0};

// All in host order.
struct Subnet {
    std::uint32_t own    = 0;
    std::uint32_t mask   = 0;
    std::uint32_t router = 0;

    bool contains(std::uint32_t address) const
    {
        return (address & mask) == (own & mask);
    }
};

std::array<std::uint8_t, 4> bytesOf(std::uint32_t address)
{
    return {static_cast<std::uint8_t>(address >> 24U), static_cast<std::uint8_t>(address >> 16U),
            static_cast<std::uint8_t>(address >> 8U), static_cast<std::uint8_t>(address)};
}

void addDevice(const Subnet& subnet, std::uint32_t address, const std::uint8_t* hardware_address)
{
    std::lock_guard<std::mutex> lock(devices_mutex);
    const auto bytes = bytesOf(address);
    if (std::any_of(devices.begin(), devices.end(),
                    [&bytes](const Found& other) { return other.device.address == bytes; })) {
        return;
    }
    Found found;
    found.device.address = bytes;
    std::copy_n(hardware_address, found.device.hardwareAddress.size(), found.device.hardwareAddress.begin());
    found.device.router = address == subnet.router;
    found.device.self   = address == subnet.own;
    devices.push_back(std::move(found));
}

// One step of the search, inside the network task.
struct Step {
    struct Entry {
        std::uint32_t address = 0;
        std::array<std::uint8_t, 6> hardwareAddress{};
    };

    netif* interface    = nullptr;
    std::uint32_t first = 0;
    std::uint32_t last  = 0;
    std::vector<Entry> answers;
};

esp_err_t runStep(void* argument)
{
    auto& step = *static_cast<Step*>(argument);
    // The table only holds ten devices: collect them before asking for more.
    for (std::size_t index = 0; index < ARP_TABLE_SIZE; ++index) {
        ip4_addr_t* address        = nullptr;
        netif* interface           = nullptr;
        eth_addr* hardware_address = nullptr;
        if (etharp_get_entry(index, &address, &interface, &hardware_address) != 0 && interface == step.interface) {
            Step::Entry entry;
            entry.address = lwip_ntohl(address->addr);
            std::copy_n(hardware_address->addr, entry.hardwareAddress.size(), entry.hardwareAddress.begin());
            step.answers.push_back(entry);
        }
    }
    for (std::uint32_t address = step.first; address < step.last; ++address) {
        ip4_addr_t target = {};
        target.addr       = lwip_htonl(address);
        etharp_request(step.interface, &target);
    }
    return ESP_OK;
}

void collect(Step& step, const Subnet& subnet)
{
    step.answers.clear();
    esp_netif_tcpip_exec(runStep, &step);
    for (const auto& entry : step.answers) {
        if (subnet.contains(entry.address)) {
            addDevice(subnet, entry.address, entry.hardwareAddress.data());
        }
    }
}

void receiveNames(int socket, int milliseconds, std::vector<std::uint8_t>& packet)
{
    const std::int64_t end = esp_timer_get_time() + static_cast<std::int64_t>(milliseconds) * 1000;
    while (!cancelled && esp_timer_get_time() < end) {
        sockaddr_in source     = {};
        socklen_t source_size  = sizeof(source);
        const ssize_t received = recvfrom(socket, packet.data(), packet.size(), MSG_DONTWAIT,
                                          reinterpret_cast<sockaddr*>(&source), &source_size);
        if (received <= 0) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        mdns::Description description;
        if (!mdns::readAnswer(packet.data(), static_cast<std::size_t>(received), description)) {
            continue;
        }
        const auto address = bytesOf(lwip_ntohl(source.sin_addr.s_addr));
        std::lock_guard<std::mutex> lock(devices_mutex);
        for (auto& found : devices) {
            if (found.device.address == address) {
                mdns::merge(found.description, description);
            }
        }
    }
}

void ask(int socket, const std::vector<std::uint8_t>& packet)
{
    sockaddr_in target     = {};
    target.sin_family      = AF_INET;
    target.sin_port        = lwip_htons(MdnsPort);
    target.sin_addr.s_addr = lwip_htonl(0xE00000FBU);
    // A lost question is asked again in the next round.
    sendto(socket, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
}

void searchNames(const Subnet& subnet)
{
    // Answers come back to this socket because it does not use the port of multicast DNS.
    const int socket = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket < 0) {
        ESP_LOGW(Tag, "no socket for the names");
        return;
    }
    in_addr interface  = {};
    interface.s_addr   = lwip_htonl(subnet.own);
    const u8_t hops    = 255;
    const bool success = setsockopt(socket, IPPROTO_IP, IP_MULTICAST_IF, &interface, sizeof(interface)) == 0 &&
                         setsockopt(socket, IPPROTO_IP, IP_MULTICAST_TTL, &hops, sizeof(hops)) == 0;
    std::vector<std::uint8_t> packet(PacketSize);
    for (int round = 0; success && round < Rounds && !cancelled; ++round) {
        ask(socket, mdns::serviceQuery());
        receiveNames(socket, 1500, packet);

        std::vector<std::array<std::uint8_t, 4>> unnamed;
        {
            std::lock_guard<std::mutex> lock(devices_mutex);
            for (const auto& found : devices) {
                if (found.description.rank == 0 && !found.device.self) {
                    unnamed.push_back(found.device.address);
                }
            }
        }
        for (const auto& address : unnamed) {
            const std::uint8_t bytes[4] = {address[0], address[1], address[2], address[3]};
            ask(socket, mdns::addressQuery(bytes));
            receiveNames(socket, 30, packet);
        }
        receiveNames(socket, 800, packet);
        progress = 80 + 20 * (round + 1) / Rounds;
    }
    lwip_close(socket);
}

void search()
{
    esp_netif_t* station        = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t address = {};
    if (station == nullptr || esp_netif_get_ip_info(station, &address) != ESP_OK || address.ip.addr == 0) {
        ESP_LOGW(Tag, "not connected");
        return;
    }
    Subnet subnet;
    subnet.own    = lwip_ntohl(address.ip.addr);
    subnet.mask   = lwip_ntohl(address.netmask.addr) | MaximumMask;
    subnet.router = lwip_ntohl(address.gw.addr);

    std::uint8_t own[6] = {};
    if (esp_netif_get_mac(station, own) == ESP_OK) {
        addDevice(subnet, subnet.own, own);
    }

    Step step;
    step.interface            = static_cast<netif*>(esp_netif_get_netif_impl(station));
    const std::uint32_t first = (subnet.own & subnet.mask) + 1;
    const std::uint32_t last  = (subnet.own | ~subnet.mask);
    if (step.interface == nullptr || first >= last) {
        return;
    }
    const std::uint32_t count = last - first;
    for (int round = 0; round < Rounds && !cancelled; ++round) {
        for (std::uint32_t offset = 0; offset < count && !cancelled; offset += RequestsPerStep) {
            step.first = first + offset;
            step.last  = std::min(step.first + RequestsPerStep, last);
            collect(step, subnet);
            vTaskDelay(pdMS_TO_TICKS(StepMs));
            progress = static_cast<int>((static_cast<std::uint32_t>(round) * count + offset) * 80U /
                                        (static_cast<std::uint32_t>(Rounds) * count));
        }
        step.first = 0;
        step.last  = 0;
        for (int waited = 0; waited < LastAnswersMs && !cancelled; waited += StepMs) {
            collect(step, subnet);
            vTaskDelay(pdMS_TO_TICKS(StepMs));
        }
    }
    searchNames(subnet);
}

void searchTask(void*)
{
    search();
    progress = 100;
    running  = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool Hal::startLanScan()
{
    if (running) {
        return true;
    }
    if (!isWifiConnected()) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(devices_mutex);
        devices.clear();
    }
    cancelled = false;
    progress  = 0;
    running   = true;
    if (xTaskCreate(searchTask, "lan_scan", TaskStackSize, nullptr, 3, nullptr) != pdPASS) {
        running = false;
        return false;
    }
    return true;
}

void Hal::stopLanScan()
{
    cancelled = true;
    // At most one step.
    while (running) {
        vTaskDelay(1);
    }
    std::lock_guard<std::mutex> lock(devices_mutex);
    std::vector<Found>().swap(devices);
}

int Hal::lanScanProgress() const
{
    return progress;
}

std::vector<LanDevice> Hal::lanDevices()
{
    std::lock_guard<std::mutex> lock(devices_mutex);
    std::vector<LanDevice> result;
    result.reserve(devices.size());
    for (const auto& found : devices) {
        result.push_back(found.device);
        result.back().name = found.description.name;
        result.back().kind = found.description.kind;
    }
    return result;
}
