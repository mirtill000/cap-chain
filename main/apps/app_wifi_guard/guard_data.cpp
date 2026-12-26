/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "guard_data.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cstdio>

namespace {

using wifi_guard::Bssid;

constexpr std::size_t MaximumNetworks     = 10;
constexpr std::size_t MaximumAccessPoints = 16;
constexpr std::uint32_t MinuteMs          = 60000;

std::string compactText(const Bssid& bssid)
{
    char text[13] = {};
    std::snprintf(text, sizeof(text), "%02X%02X%02X%02X%02X%02X", bssid[0], bssid[1], bssid[2], bssid[3], bssid[4],
                  bssid[5]);
    return text;
}

bool parseBssid(std::string_view text, Bssid& bssid)
{
    if (text.size() != bssid.size() * 2) {
        return false;
    }
    constexpr std::string_view Digits = "0123456789ABCDEF";
    for (std::size_t index = 0; index < bssid.size(); ++index) {
        const auto high = Digits.find(text[index * 2]);
        const auto low  = Digits.find(text[index * 2 + 1]);
        if (high == std::string_view::npos || low == std::string_view::npos) {
            return false;
        }
        bssid[index] = static_cast<std::uint8_t>(high << 4U | low);
    }
    return true;
}

}  // namespace

namespace wifi_guard {

std::string bssidText(const Bssid& bssid)
{
    char text[18] = {};
    std::snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", bssid[0], bssid[1], bssid[2], bssid[3], bssid[4],
                  bssid[5]);
    return text;
}

Trust Trust::load(const std::string& text)
{
    Trust trust;
    JsonDocument document;
    if (deserializeJson(document, text) != DeserializationError::Ok) {
        return trust;
    }
    for (const auto item : document.as<JsonArrayConst>()) {
        const std::string ssid = item["ssid"] | "";
        for (const auto value : item["ids"].as<JsonArrayConst>()) {
            Bssid bssid{};
            if (!ssid.empty() && parseBssid(value | "", bssid)) {
                trust.set(ssid, bssid, true);
            }
        }
    }
    return trust;
}

std::string Trust::save() const
{
    JsonDocument document;
    const auto list = document.to<JsonArray>();
    for (const auto& entry : _entries) {
        const auto item = list.add<JsonObject>();
        item["ssid"]    = entry.ssid;
        const auto ids  = item["ids"].to<JsonArray>();
        for (const auto& bssid : entry.bssids) {
            ids.add(compactText(bssid));
        }
    }
    std::string text;
    serializeJson(document, text);
    return text;
}

bool Trust::trusted(const std::string& ssid, const Bssid& bssid) const
{
    return std::any_of(_entries.begin(), _entries.end(), [&](const Entry& entry) {
        return entry.ssid == ssid && std::find(entry.bssids.begin(), entry.bssids.end(), bssid) != entry.bssids.end();
    });
}

bool Trust::learned(const std::string& ssid) const
{
    return std::any_of(_entries.begin(), _entries.end(), [&](const Entry& entry) { return entry.ssid == ssid; });
}

bool Trust::set(const std::string& ssid, const Bssid& bssid, bool is_trusted)
{
    auto entry = std::find_if(_entries.begin(), _entries.end(), [&](const Entry& other) { return other.ssid == ssid; });
    if (!is_trusted) {
        if (entry != _entries.end()) {
            entry->bssids.erase(std::remove(entry->bssids.begin(), entry->bssids.end(), bssid), entry->bssids.end());
            if (entry->bssids.empty()) {
                _entries.erase(entry);
            }
        }
        return true;
    }
    if (trusted(ssid, bssid)) {
        return true;
    }
    if (entry == _entries.end()) {
        if (_entries.size() >= MaximumNetworks) {
            return false;
        }
        entry = _entries.insert(_entries.end(), {ssid, {}});
    }
    if (entry->bssids.size() >= MaximumAccessPoints) {
        return false;
    }
    entry->bssids.push_back(bssid);
    return true;
}

std::vector<Watched> compare(const std::vector<std::string>& saved, const std::vector<WifiNetwork>& networks,
                             const Trust& trust)
{
    std::vector<Watched> result;
    for (const auto& ssid : saved) {
        Watched watched;
        watched.ssid    = ssid;
        watched.learned = trust.learned(ssid);
        for (const auto& network : networks) {
            if (network.ssid == ssid) {
                const bool is_trusted = trust.trusted(ssid, network.bssid);
                watched.accessPoints.push_back({network, is_trusted});
                watched.unknown += is_trusted ? 0 : 1;
            }
        }
        result.push_back(std::move(watched));
    }
    return result;
}

void Disconnections::add(std::uint32_t now, int count)
{
    if (count > 0) {
        _entries.push_back({now, count});
    }
}

int Disconnections::lastMinute(std::uint32_t now)
{
    while (!_entries.empty() && now - _entries.front().at > MinuteMs) {
        _entries.pop_front();
    }
    int count = 0;
    for (const auto& entry : _entries) {
        count += entry.count;
    }
    return count;
}

}  // namespace wifi_guard
