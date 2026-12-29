/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"
#include "time_sync.h"

#include <atomic>
#include <esp_log.h>
#include <esp_netif_sntp.h>
#include <esp_timer.h>
#include <sys/time.h>

namespace {

constexpr char Tag[]    = "HAL-TIME";
constexpr char Server[] = "pool.ntp.org";

hal::TimeSync time_sync;
// Seconds since 1970 when the device started, given by the network task. 0 without an answer.
std::atomic<std::int64_t> started_at_us{0};

void answered(timeval* time)
{
    if (hal::isPlausibleTime(time->tv_sec)) {
        started_at_us = static_cast<std::int64_t>(time->tv_sec) * 1000000 + time->tv_usec - esp_timer_get_time();
    }
}

}  // namespace

namespace hal::internal {

void timeSyncUpdate(std::uint32_t now)
{
    const auto& settings = GetHAL().deviceSettings();
    const bool allowed   = (settings.autoTimeSync || time_sync.requested()) && canSyncTime(settings.timezone);
    const auto step      = time_sync.update(now, allowed, GetHAL().isWifiConnected());
    if (step == TimeSync::Step::Start) {
        started_at_us             = 0;
        esp_sntp_config_t config  = ESP_NETIF_SNTP_DEFAULT_CONFIG(Server);
        config.wait_for_sync      = false;
        config.sync_cb            = answered;
        const esp_err_t requested = esp_netif_sntp_init(&config);
        if (requested != ESP_OK) {
            ESP_LOGW(Tag, "cannot ask for the time: %s", esp_err_to_name(requested));
        }
    } else if (step == TimeSync::Step::Stop) {
        esp_netif_sntp_deinit();
    }
    if (const std::int64_t start = started_at_us.exchange(0); start != 0) {
        // To the nearest second.
        if (rtcCorrect(static_cast<std::time_t>((start + esp_timer_get_time() + 500000) / 1000000))) {
            time_sync.synced(now);
        } else {
            ESP_LOGW(Tag, "cannot correct the clock");
        }
    }
}

}  // namespace hal::internal

std::optional<std::uint32_t> Hal::timeSyncAge()
{
    return time_sync.age(millis());
}

void Hal::requestTimeSync(bool wanted)
{
    time_sync.request(wanted);
}

bool Hal::isTimeSyncRequested() const
{
    return time_sync.requested();
}
