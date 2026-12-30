/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mooncake_log.h>
#include <random>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

// The radio between two simulators of the same computer: each one has a socket in a common folder.
// CHAIN_CAPTAIN_SIMU_LINK is that folder, _LINK_DELAY the milliseconds that a packet takes and _LINK_LOSS how many out
// of a hundred are lost.

namespace {

constexpr std::string_view Tag = "HAL-LINK";

int descriptor = -1;
std::filesystem::path own_path;

struct Travelling {
    std::uint32_t at;
    LinkPacket packet;
};
std::deque<Travelling> travelling;

int setting(const char* name)
{
    const char* value = std::getenv(name);
    return value == nullptr ? 0 : std::atoi(value);
}

std::filesystem::path folder()
{
    const char* value = std::getenv("CHAIN_CAPTAIN_SIMU_LINK");
    return value != nullptr ? std::filesystem::path(value) : std::filesystem::temp_directory_path() / "capitano-link";
}

sockaddr_un socketAddress(const std::filesystem::path& path)
{
    sockaddr_un address    = {};
    address.sun_family     = AF_UNIX;
    const std::string text = path.string();
    std::copy_n(text.begin(), std::min(text.size(), sizeof(address.sun_path) - 1), address.sun_path);
    return address;
}

std::string nameOf(const std::array<std::uint8_t, 6>& address)
{
    std::string name;
    for (const auto byte : address) {
        constexpr char Digits[] = "0123456789abcdef";
        name += {Digits[byte >> 4U], Digits[byte & 15U]};
    }
    return name;
}

}  // namespace

bool Hal::startLink()
{
    if (descriptor >= 0) {
        return true;
    }
    std::error_code error;
    std::filesystem::create_directories(folder(), error);
    own_path   = folder() / nameOf(linkAddress());
    descriptor = socket(AF_UNIX, SOCK_DGRAM, 0);
    std::filesystem::remove(own_path, error);
    const auto address = socketAddress(own_path);
    if (descriptor < 0 || bind(descriptor, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        mclog::tagError(Tag, "cannot open the socket {}", own_path.string());
        stopLink();
        return false;
    }
    travelling.clear();
    mclog::tagInfo(Tag, "started as {}", own_path.string());
    return true;
}

void Hal::stopLink()
{
    if (descriptor < 0) {
        return;
    }
    ::close(descriptor);
    descriptor = -1;
    std::error_code error;
    std::filesystem::remove(own_path, error);
    mclog::tagInfo(Tag, "stopped");
}

std::array<std::uint8_t, 6> Hal::linkAddress()
{
    static std::array<std::uint8_t, 6> address{};
    if (address[0] != 0) {
        return address;
    }
    // Kept with the other saved things, as the one of a device never changes.
    std::string saved = loadAppText("simu_address");
    if (saved.size() != 12) {
        std::array<std::uint8_t, 6> made = {0x02, 0, 0, 0, 0, 0};
        const std::uint32_t number       = randomU32();
        for (std::size_t index = 0; index < 4; ++index) {
            made[index + 2] = static_cast<std::uint8_t>(number >> (8 * index));
        }
        saved = nameOf(made);
        saveAppText("simu_address", saved);
    }
    for (std::size_t index = 0; index < address.size(); ++index) {
        address[index] = static_cast<std::uint8_t>(std::stoi(saved.substr(index * 2, 2), nullptr, 16));
    }
    return address;
}

bool Hal::sendLink(const std::array<std::uint8_t, 6>& to, const std::uint8_t* data, std::size_t size)
{
    if (descriptor < 0 || size > LinkPacket::MaximumSize) {
        return false;
    }
    static std::minstd_rand chance{std::random_device{}()};
    static const int loss = setting("CHAIN_CAPTAIN_SIMU_LINK_LOSS");
    if (static_cast<int>(chance() % 100U) < loss) {
        return true;
    }
    const bool everyone = std::all_of(to.begin(), to.end(), [](std::uint8_t byte) { return byte == 0xff; });
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder(), error)) {
        if (entry.path() != own_path && (everyone || entry.path().filename() == nameOf(to))) {
            const auto address = socketAddress(entry.path());
            sendto(descriptor, data, size, MSG_DONTWAIT, reinterpret_cast<const sockaddr*>(&address), sizeof(address));
        }
    }
    return true;
}

bool Hal::receiveLink(LinkPacket& packet)
{
    static const auto delay = static_cast<std::uint32_t>(setting("CHAIN_CAPTAIN_SIMU_LINK_DELAY"));
    const std::uint32_t now = millis();
    while (descriptor >= 0) {
        LinkPacket next;
        sockaddr_un from  = {};
        socklen_t length  = sizeof(from);
        const auto result = recvfrom(descriptor, next.data.data(), next.data.size(), MSG_DONTWAIT,
                                     reinterpret_cast<sockaddr*>(&from), &length);
        if (result <= 0) {
            break;
        }
        const std::string name = std::filesystem::path(from.sun_path).filename().string();
        if (name.size() != 12) {
            continue;
        }
        for (std::size_t index = 0; index < next.from.size(); ++index) {
            next.from[index] = static_cast<std::uint8_t>(std::stoi(name.substr(index * 2, 2), nullptr, 16));
        }
        next.size = static_cast<std::size_t>(result);
        travelling.push_back({now + delay, next});
    }
    if (travelling.empty() || static_cast<std::int32_t>(now - travelling.front().at) < 0) {
        return false;
    }
    packet = travelling.front().packet;
    travelling.pop_front();
    return true;
}
