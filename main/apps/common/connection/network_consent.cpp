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

constexpr char SavedKey[]             = "lan_networks";
constexpr std::size_t MaximumNetworks = 16;

std::vector<std::string> load()
{
    std::vector<std::string> names;
    JsonDocument document;
    if (deserializeJson(document, GetHAL().loadAppText(SavedKey)) == DeserializationError::Ok) {
        for (const auto item : document.as<JsonArrayConst>()) {
            names.emplace_back(item | "");
        }
    }
    return names;
}

}  // namespace

namespace common {

bool isNetworkApproved(const std::string& name)
{
    const auto names = load();
    return !name.empty() && std::find(names.begin(), names.end(), name) != names.end();
}

bool approveNetwork(const std::string& name)
{
    if (name.empty()) {
        return false;
    }
    auto names = load();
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
    return GetHAL().saveAppText(SavedKey, text);
}

}  // namespace common
