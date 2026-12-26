/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "known_devices.h"

#include <algorithm>
#include <cstdio>

namespace {

constexpr std::size_t CodeSize = 8;

// FNV-1a
std::uint32_t codeOf(const char* data, std::size_t size)
{
    std::uint32_t code = 2166136261U;
    for (std::size_t index = 0; index < size; ++index) {
        code = (code ^ static_cast<std::uint8_t>(data[index])) * 16777619U;
    }
    return code;
}

std::uint32_t codeOf(std::string_view text)
{
    return codeOf(text.data(), text.size());
}

std::uint32_t codeOf(const lan_devices::HardwareAddress& address)
{
    return codeOf(reinterpret_cast<const char*>(address.data()), address.size());
}

bool parseCode(std::string_view text, std::uint32_t& code)
{
    std::uint32_t value = 0;
    for (const char digit : text) {
        const bool number = digit >= '0' && digit <= '9';
        if (!number && (digit < 'a' || digit > 'f')) {
            return false;
        }
        value = value << 4 | static_cast<std::uint32_t>(number ? digit - '0' : digit - 'a' + 10);
    }
    code = value;
    return text.size() == CodeSize;
}

void append(std::string& text, std::uint32_t code)
{
    char digits[CodeSize + 1] = {};
    std::snprintf(digits, sizeof(digits), "%08lx", static_cast<unsigned long>(code));
    text += digits;
}

template <typename Items>
void keepNewest(Items& items, std::size_t maximum)
{
    if (items.size() > maximum) {
        items.erase(items.begin(), items.end() - static_cast<std::ptrdiff_t>(maximum));
    }
}

}  // namespace

namespace lan_devices {

// A line for each network: its code, then those of the devices, without spaces.
void KnownDevices::load(std::string_view text)
{
    _networks.clear();
    while (!text.empty()) {
        const auto line = text.substr(0, text.find('\n'));
        text.remove_prefix(std::min(text.size(), line.size() + 1));
        Network network;
        bool valid = !line.empty() && line.size() % CodeSize == 0 && parseCode(line.substr(0, CodeSize), network.code);
        for (std::size_t offset = CodeSize; valid && offset < line.size(); offset += CodeSize) {
            valid = parseCode(line.substr(offset, CodeSize), network.devices.emplace_back());
        }
        if (valid) {
            keepNewest(network.devices, MaximumDevices);
            _networks.push_back(std::move(network));
        }
    }
    keepNewest(_networks, MaximumNetworks);
}

std::string KnownDevices::save() const
{
    std::string text;
    for (const auto& network : _networks) {
        append(text, network.code);
        for (const auto device : network.devices) {
            append(text, device);
        }
        text += '\n';
    }
    return text;
}

const KnownDevices::Network* KnownDevices::find(std::string_view name) const
{
    const auto found = std::find_if(_networks.begin(), _networks.end(),
                                    [code = codeOf(name)](const auto& network) { return network.code == code; });
    return found == _networks.end() ? nullptr : &*found;
}

bool KnownDevices::knowsNetwork(std::string_view name) const
{
    return find(name) != nullptr;
}

bool KnownDevices::isNew(std::string_view network, const HardwareAddress& device) const
{
    const auto* known = find(network);
    return known != nullptr &&
           std::find(known->devices.begin(), known->devices.end(), codeOf(device)) == known->devices.end();
}

void KnownDevices::learn(std::string_view network, const std::vector<HardwareAddress>& devices)
{
    Network updated;
    if (const auto* known = find(network); known != nullptr) {
        updated = *known;
        _networks.erase(_networks.begin() + (known - _networks.data()));
    }
    updated.code = codeOf(network);
    for (const auto& device : devices) {
        const auto code = codeOf(device);
        updated.devices.erase(std::remove(updated.devices.begin(), updated.devices.end(), code), updated.devices.end());
        updated.devices.push_back(code);
    }
    keepNewest(updated.devices, MaximumDevices);
    _networks.push_back(std::move(updated));
    keepNewest(_networks, MaximumNetworks);
}

}  // namespace lan_devices
