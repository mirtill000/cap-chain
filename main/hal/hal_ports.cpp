/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <fcntl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <memory>
#include <mutex>
#include <utility>

namespace {

constexpr char Tag[]                    = "HAL-PORTS";
constexpr std::uint32_t TaskStackSize   = 4096;
constexpr std::size_t MaximumPorts      = 64;
constexpr std::size_t ConnectionsAtOnce = 4;
constexpr std::int64_t AnswerUs         = 800 * 1000;
constexpr std::uint32_t MaximumMask     = 0xFFFFFF00U;

struct Request {
    std::uint32_t address = 0;
    std::vector<std::uint16_t> ports;
};

struct Attempt {
    int socket         = -1;
    std::uint16_t port = 0;
};

std::mutex open_mutex;
std::vector<std::uint16_t> open_ports;
std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::atomic<int> progress{0};

// Both in host order. The same limits of the search for devices.
bool isNeighbour(std::uint32_t address)
{
    esp_netif_t* station    = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t own = {};
    if (station == nullptr || esp_netif_get_ip_info(station, &own) != ESP_OK || own.ip.addr == 0) {
        return false;
    }
    const std::uint32_t mask = lwip_ntohl(own.netmask.addr) | MaximumMask;
    return (address & mask) == (lwip_ntohl(own.ip.addr) & mask);
}

void addOpen(std::uint16_t port)
{
    std::lock_guard<std::mutex> lock(open_mutex);
    open_ports.push_back(port);
    std::sort(open_ports.begin(), open_ports.end());
}

Attempt begin(std::uint32_t address, std::uint16_t port)
{
    Attempt attempt;
    attempt.port   = port;
    attempt.socket = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (attempt.socket < 0) {
        ESP_LOGW(Tag, "no socket for port %u", port);
        return attempt;
    }
    lwip_fcntl(attempt.socket, F_SETFL, lwip_fcntl(attempt.socket, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in target     = {};
    target.sin_family      = AF_INET;
    target.sin_port        = lwip_htons(port);
    target.sin_addr.s_addr = lwip_htonl(address);
    const int result       = lwip_connect(attempt.socket, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
    if (result == 0) {
        addOpen(port);
    }
    if (result == 0 || errno != EINPROGRESS) {
        lwip_close(attempt.socket);
        attempt.socket = -1;
    }
    return attempt;
}

// Waits until every connection was accepted, refused or ignored.
void finish(std::vector<Attempt>& attempts)
{
    const std::int64_t end = esp_timer_get_time() + AnswerUs;
    while (!cancelled && esp_timer_get_time() < end) {
        fd_set writable;
        FD_ZERO(&writable);
        int last = -1;
        for (const auto& attempt : attempts) {
            if (attempt.socket >= 0) {
                FD_SET(attempt.socket, &writable);
                last = std::max(last, attempt.socket);
            }
        }
        if (last < 0) {
            break;
        }
        timeval wait  = {.tv_sec = 0, .tv_usec = 50 * 1000};
        const int set = lwip_select(last + 1, nullptr, &writable, nullptr, &wait);
        if (set < 0) {
            break;
        }
        for (auto& attempt : attempts) {
            if (set == 0 || attempt.socket < 0 || !FD_ISSET(attempt.socket, &writable)) {
                continue;
            }
            int error        = 0;
            socklen_t length = sizeof(error);
            if (lwip_getsockopt(attempt.socket, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error == 0) {
                addOpen(attempt.port);
            }
            lwip_close(attempt.socket);
            attempt.socket = -1;
        }
    }
    for (auto& attempt : attempts) {
        if (attempt.socket >= 0) {
            lwip_close(attempt.socket);
        }
    }
}

void check(const Request& request)
{
    for (std::size_t first = 0; first < request.ports.size() && !cancelled; first += ConnectionsAtOnce) {
        const std::size_t last = std::min(first + ConnectionsAtOnce, request.ports.size());
        std::vector<Attempt> attempts;
        attempts.reserve(ConnectionsAtOnce);
        for (std::size_t index = first; index < last; ++index) {
            attempts.push_back(begin(request.address, request.ports[index]));
        }
        finish(attempts);
        progress = static_cast<int>(last * 100 / request.ports.size());
    }
}

void checkTask(void* argument)
{
    {
        const std::unique_ptr<Request> request(static_cast<Request*>(argument));
        check(*request);
    }
    progress = 100;
    running  = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool Hal::startPortCheck(const std::array<std::uint8_t, 4>& address, std::vector<std::uint16_t> ports)
{
    const std::uint32_t target = static_cast<std::uint32_t>(address[0]) << 24U |
                                 static_cast<std::uint32_t>(address[1]) << 16U |
                                 static_cast<std::uint32_t>(address[2]) << 8U | address[3];
    if (running || ports.empty() || ports.size() > MaximumPorts || !isWifiConnected() || !isNeighbour(target)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(open_mutex);
        open_ports.clear();
    }
    cancelled    = false;
    progress     = 0;
    running      = true;
    auto request = std::make_unique<Request>(Request{target, std::move(ports)});
    if (xTaskCreate(checkTask, "port_check", TaskStackSize, request.get(), 3, nullptr) != pdPASS) {
        running = false;
        return false;
    }
    // The task deletes it.
    static_cast<void>(request.release());
    return true;
}

void Hal::stopPortCheck()
{
    cancelled = true;
    // At most one wait.
    while (running) {
        vTaskDelay(1);
    }
}

int Hal::portCheckProgress() const
{
    return progress;
}

std::vector<std::uint16_t> Hal::openPorts() const
{
    std::lock_guard<std::mutex> lock(open_mutex);
    return open_ports;
}
