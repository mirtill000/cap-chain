/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cstdlib>
#include <mooncake_log.h>
#include <string_view>

// No package is downloaded here. CHAIN_CAPTAIN_SIMU_OTA selects the outcome:
// available (default), current, network, notfound, signature, flash or nokey.

namespace {

constexpr std::uint32_t CheckMs   = 1200;
constexpr std::uint32_t InstallMs = 4000;

OtaState state           = OtaState::Idle;
OtaError failure         = OtaError::None;
std::uint32_t started_at = 0;

std::string_view scenario()
{
    const char* value = std::getenv("CHAIN_CAPTAIN_SIMU_OTA");
    return value == nullptr ? "available" : value;
}

OtaError scenarioError()
{
    const auto name = scenario();
    if (name == "network") return OtaError::Network;
    if (name == "notfound") return OtaError::NotFound;
    if (name == "signature") return OtaError::Signature;
    if (name == "nokey") return OtaError::NoKey;
    return OtaError::None;
}

}  // namespace

std::string Hal::otaCurrentVersion() const
{
    return "0.3.0";
}

std::string Hal::otaPreviousVersion() const
{
    return "0.2.0";
}

OtaStatus Hal::otaStatus() const
{
    const std::uint32_t elapsed = GetHAL().millis() - started_at;
    OtaStatus status;
    status.version = "0.4.0";
    if (state == OtaState::Checking && elapsed >= CheckMs) {
        failure = scenarioError();
        state   = failure != OtaError::None ? OtaState::Failed
                                            : (scenario() == "current" ? OtaState::UpToDate : OtaState::Available);
    } else if (state == OtaState::Installing) {
        status.progress = static_cast<int>(std::min(elapsed, InstallMs) * 100U / InstallMs);
        if (elapsed >= InstallMs) {
            failure = scenario() == "flash" ? OtaError::Flash : OtaError::None;
            state   = failure != OtaError::None ? OtaState::Failed : OtaState::Installed;
        }
    }
    status.state = state;
    status.error = failure;
    return status;
}

bool Hal::startOtaCheck()
{
    failure    = OtaError::None;
    state      = OtaState::Checking;
    started_at = millis();
    return true;
}

bool Hal::startOtaInstall()
{
    if (state != OtaState::Available) {
        return false;
    }
    state      = OtaState::Installing;
    started_at = millis();
    return true;
}

void Hal::cancelOta()
{
    state   = OtaState::Idle;
    failure = OtaError::None;
}

bool Hal::restorePreviousVersion()
{
    return true;
}

void Hal::restart()
{
    mclog::tagInfo("HAL", "restart requested");
    // Other threads are still running: skip the destructors, as a real restart does.
    std::_Exit(0);
}
