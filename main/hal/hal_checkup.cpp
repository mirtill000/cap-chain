/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_system.h>
#include <nvs.h>

namespace {

constexpr char Tag[]            = "HAL-CHECKUP";
constexpr char CrashKey[]       = "crash";
constexpr std::uint32_t Written = 0x43415049;

// Not erased by a restart, unless the current goes away.
struct OpenApp {
    std::uint32_t mark;
    char name[24];
};
RTC_NOINIT_ATTR OpenApp open_app;

struct Reason {
    const char* text;
    bool crash;
};

Reason reasonOf(esp_reset_reason_t reason)
{
    switch (reason) {
        case ESP_RST_POWERON:
        case ESP_RST_EXT:
            return {"Turned on", false};
        case ESP_RST_SW:
            return {"Restarted by Capitano", false};
        case ESP_RST_USB:
        case ESP_RST_JTAG:
            return {"Restarted by USB", false};
        case ESP_RST_PANIC:
        case ESP_RST_CPU_LOCKUP:
            return {"Error", true};
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
            return {"Frozen", true};
        case ESP_RST_BROWNOUT:
        case ESP_RST_PWR_GLITCH:
            return {"Low voltage", true};
        default:
            return {"Unknown", false};
    }
}

std::string openAppName()
{
    if (open_app.mark != Written) {
        return "Startup";
    }
    open_app.name[sizeof(open_app.name) - 1] = '\0';
    const std::string name                   = open_app.name;
    const bool readable =
        std::all_of(name.begin(), name.end(), [](char letter) { return letter >= ' ' && letter <= '~'; });
    return name.empty() || !readable ? "Startup" : name;
}

}  // namespace

namespace hal::internal {

// Nobody reads the log of a device in a pocket.
void checkupInit()
{
    const Reason reason = reasonOf(esp_reset_reason());
    ESP_LOGI(Tag, "%s", reason.text);
    if (reason.crash) {
        constexpr std::array<const char*, 12> Months = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

        std::string text = std::string(reason.text) + " in " + openAppName() + ", " + GetHAL().otaCurrentVersion();
        DateTime now;
        if (GetHAL().getDateTime(now)) {
            char date[24] = {};
            std::snprintf(date, sizeof(date), ", %d %s %02d:%02d", now.day,
                          Months[static_cast<std::size_t>(now.month - 1) % Months.size()], now.hour, now.minute);
            text += date;
        }
        ESP_LOGW(Tag, "%s", text.c_str());
        GetHAL().saveAppText(CrashKey, text);
    }
    open_app.mark = 0;
}

}  // namespace hal::internal

void Hal::noteOpenApp(const std::string& name)
{
    std::snprintf(open_app.name, sizeof(open_app.name), "%s", name.c_str());
    open_app.mark = Written;
}

DeviceCheckup Hal::checkup()
{
    DeviceCheckup result;
    result.restart         = reasonOf(esp_reset_reason()).text;
    result.lastCrash       = loadAppText(CrashKey);
    result.memoryFree      = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    result.memoryLargest   = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    result.memoryMinimum   = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    result.externalFree    = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    nvs_stats_t statistics = {};
    if (nvs_get_stats(nullptr, &statistics) == ESP_OK) {
        // Without the page that must stay free.
        const std::size_t whole = statistics.used_entries + statistics.available_entries;
        result.settingsUsed     = whole == 0 ? -1 : static_cast<int>(statistics.used_entries * 100 / whole);
    }
    return result;
}
