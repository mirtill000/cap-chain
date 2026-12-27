/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>

// Invented answers of the invented devices of hal_lan.cpp, in three seconds.

namespace {

constexpr std::uint32_t DurationMs        = 3000;
constexpr std::uint32_t ServiceDurationMs = 2500;

std::vector<std::uint16_t> checked;
std::vector<std::uint16_t> answering;
std::uint32_t started_at = 0;

std::vector<ServiceAnswer> replies;
std::uint32_t asked_at = 0;

std::string replyOf(std::uint8_t host, std::uint16_t port)
{
    const std::string page = "HTTP/1.1 200 OK\r\nServer: ";
    switch (host * 100000 + port) {
        case 100022:
            return "SSH-2.0-dropbear_2022.83\r\n";
        case 100080:
            return "HTTP/1.1 302 Found\r\nServer: uhttpd\r\nLocation: https://192.0.2.1/\r\n\r\n";
        case 100443:
            return page + "uhttpd\r\n\r\n<html><title>OpenWrt - LuCI</title></html>";
        case 3101900:
            return "HTTP/1.1 200 OK\r\nSERVER: Linux UPnP/1.0\r\n\r\nHTTP/1.1 200 OK\r\n\r\n<root><deviceType>"
                   "urn:schemas-upnp-org:device:MediaRenderer:1</deviceType><friendlyName>Living Room</friendlyName>"
                   "<manufacturer>Example</manufacturer><modelName>Speaker 2</modelName></root>";
        case 4000080:
        case 4000631:
            return page + "Example Print/3.1\r\n\r\n<title>Office Printer</title>";
        default:
            return "";
    }
}

}  // namespace

bool Hal::startPortCheck(const std::array<std::uint8_t, 4>& address, std::vector<std::uint16_t> ports)
{
    checked    = std::move(ports);
    started_at = millis();
    switch (address[3]) {
        case 1:
            answering = {22, 53, 80, 443};
            break;
        case 31:
            answering = {8008, 8009};
            break;
        case 40:
            answering = {80, 443, 515, 631, 9100};
            break;
        default:
            answering.clear();
            break;
    }
    return true;
}

void Hal::stopPortCheck()
{
    checked.clear();
}

int Hal::portCheckProgress() const
{
    return static_cast<int>(std::min(GetHAL().millis() - started_at, DurationMs) * 100 / DurationMs);
}

std::vector<std::uint16_t> Hal::openPorts() const
{
    const std::size_t count = checked.size() * static_cast<std::size_t>(portCheckProgress()) / 100;
    std::vector<std::uint16_t> result;
    for (std::size_t index = 0; index < count; ++index) {
        if (std::find(answering.begin(), answering.end(), checked[index]) != answering.end()) {
            result.push_back(checked[index]);
        }
    }
    return result;
}

bool Hal::startServiceCheck(const std::array<std::uint8_t, 4>& address, std::vector<ServiceRequest> requests)
{
    replies.clear();
    for (const auto& request : requests) {
        const bool signs = request.port == 443 && address[3] == 1;
        replies.push_back({request.port, request.question, replyOf(address[3], request.port),
                           signs ? "O=OpenWrt, CN=gateway.example" : ""});
    }
    asked_at = millis();
    return true;
}

void Hal::stopServiceCheck()
{
    replies.clear();
}

int Hal::serviceCheckProgress() const
{
    return static_cast<int>(std::min(GetHAL().millis() - asked_at, ServiceDurationMs) * 100 / ServiceDurationMs);
}

std::vector<ServiceAnswer> Hal::serviceAnswers() const
{
    const std::size_t count = replies.size() * static_cast<std::size_t>(serviceCheckProgress()) / 100;
    return {replies.begin(), replies.begin() + static_cast<std::ptrdiff_t>(count)};
}
