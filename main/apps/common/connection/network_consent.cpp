/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "network_consent.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <hal/hal.h>
#include <vector>

namespace {

constexpr std::size_t MaximumNetworks = 16;

const char* savedKey(common::NetworkUse use)
{
    return use == common::NetworkUse::CheckPorts ? "port_networks" : "lan_networks";
}

std::vector<std::string> load(common::NetworkUse use)
{
    std::vector<std::string> names;
    JsonDocument document;
    if (deserializeJson(document, GetHAL().loadAppText(savedKey(use))) == DeserializationError::Ok) {
        for (const auto item : document.as<JsonArrayConst>()) {
            names.emplace_back(item | "");
        }
    }
    return names;
}

}  // namespace

namespace common {

bool isNetworkApproved(const std::string& name, NetworkUse use)
{
    const auto names = load(use);
    return !name.empty() && std::find(names.begin(), names.end(), name) != names.end();
}

bool approveNetwork(const std::string& name, NetworkUse use)
{
    if (name.empty()) {
        return false;
    }
    auto names = load(use);
    names.erase(std::remove(names.begin(), names.end(), name), names.end());
    names.push_back(name);
    // The oldest one is asked again.
    if (names.size() > MaximumNetworks) {
        names.erase(names.begin());
    }
    JsonDocument document;
    const auto list = document.to<JsonArray>();
    for (const auto& item : names) {
        list.add(item);
    }
    std::string text;
    serializeJson(document, text);
    return GetHAL().saveAppText(savedKey(use), text);
}

}  // namespace common
