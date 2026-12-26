/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <esp_log.h>
#include <nvs.h>

namespace {

constexpr char Tag[]       = "HAL-TEXT";
constexpr char Namespace[] = "capitano";

}  // namespace

std::string Hal::loadAppText(const char* key) const
{
    nvs_handle_t handle = 0;
    if (nvs_open(Namespace, NVS_READONLY, &handle) != ESP_OK) {
        return {};
    }
    std::size_t length = 0;
    std::string text;
    if (nvs_get_str(handle, key, nullptr, &length) == ESP_OK && length > 1) {
        text.resize(length);
        if (nvs_get_str(handle, key, text.data(), &length) == ESP_OK) {
            text.resize(length - 1);
        } else {
            text.clear();
        }
    }
    nvs_close(handle);
    return text;
}

bool Hal::saveAppText(const char* key, const std::string& text)
{
    nvs_handle_t handle = 0;
    esp_err_t result    = nvs_open(Namespace, NVS_READWRITE, &handle);
    if (result == ESP_OK) {
        result = nvs_set_str(handle, key, text.c_str());
        if (result == ESP_OK) {
            result = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (result != ESP_OK) {
        ESP_LOGE(Tag, "cannot save %s: %s", key, esp_err_to_name(result));
    }
    return result == ESP_OK;
}
