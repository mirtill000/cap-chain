/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <apps/app_remotes/ir_protocol.h>
#include <cstdlib>
#include <mooncake_log.h>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

constexpr std::string_view Tag                  = "HAL-IR";
constexpr std::uint32_t SimulatedCaptureDelayMs = 900;

std::mutex storage_mutex;
std::unordered_map<std::size_t, IrRawSignal> stored_signals;

bool isValidSignal(const IrRawSignal& signal)
{
    if (signal.carrierFrequency == 0 || signal.dutyPermille == 0 || signal.dutyPermille > 1000 ||
        signal.pulses.empty() || signal.pulses.size() > IrMaximumSentPulseCount) {
        return false;
    }

    return std::all_of(signal.pulses.begin(), signal.pulses.end(),
                       [](const IrRawPulse& pulse) { return pulse.durationUs != 0; });
}

// A list of signals, such as NEC:4:8,SIRC:1:15.
bool configuredSignal(const char* variable, std::size_t number, IrRawSignal& signal)
{
    const char* configured = std::getenv(variable);
    if (configured == nullptr) {
        return false;
    }
    std::vector<remotes::IrMessage> messages;
    std::istringstream list(configured);
    std::string item;
    while (std::getline(list, item, ',')) {
        remotes::IrMessage message;
        std::replace(item.begin(), item.end(), ':', ' ');
        std::istringstream(item) >> message.protocol >> message.address >> message.command;
        messages.push_back(message);
    }
    return !messages.empty() && remotes::encodeMessage(messages[number % messages.size()], signal);
}

}  // namespace

bool Hal::sendIrNec(std::uint16_t, std::uint16_t)
{
    return _ir_power_enabled;
}

bool Hal::beginIrRaw()
{
    if (!_ir_power_enabled) {
        return false;
    }

    _ir_raw_initialized = true;
    mclog::tagInfo(Tag, "raw IR ready");
    return true;
}

void Hal::endIrRaw()
{
    cancelIrRawCapture();
    if (_ir_raw_initialized) {
        mclog::tagInfo(Tag, "raw IR stopped");
    }
    _ir_raw_initialized = false;
}

bool Hal::startIrRawCapture(std::uint32_t timeoutMs)
{
    if (!_ir_power_enabled || !_ir_raw_initialized || _ir_raw_capture_active || timeoutMs == 0) {
        return false;
    }

    _ir_raw_capture_started_at = millis();
    _ir_raw_capture_timeout_ms = timeoutMs;
    _ir_raw_capture_active     = true;
    return true;
}

IrRawCaptureResult Hal::pollIrRawCapture(IrRawSignal& signal)
{
    if (!_ir_power_enabled || !_ir_raw_initialized || !_ir_raw_capture_active) {
        return IrRawCaptureResult::Failed;
    }

    const std::uint32_t elapsed      = millis() - _ir_raw_capture_started_at;
    const std::uint32_t result_delay = std::min(SimulatedCaptureDelayMs, _ir_raw_capture_timeout_ms);
    if (elapsed < result_delay) {
        return IrRawCaptureResult::Pending;
    }

    _ir_raw_capture_active = false;
    if (_ir_raw_capture_timeout_ms < SimulatedCaptureDelayMs) {
        return IrRawCaptureResult::Timeout;
    }

    // Received in turn.
    static std::size_t received = 0;
    if (configuredSignal("CHAIN_CAPTAIN_SIMU_IR", received++, signal)) {
        return IrRawCaptureResult::Success;
    }
    signal.carrierFrequency = IrDefaultCarrierFrequency;
    signal.dutyPermille     = IrDefaultDutyPermille;
    signal.pulses           = {
        {true, 9000}, {false, 4500}, {true, 560}, {false, 560}, {true, 560}, {false, 1690}, {true, 560}, {false, 560},
    };
    return IrRawCaptureResult::Success;
}

void Hal::cancelIrRawCapture()
{
    _ir_raw_capture_active = false;
}

bool Hal::sendIrRaw(const IrRawSignal& signal)
{
    if (!_ir_power_enabled || !_ir_raw_initialized || _ir_raw_capture_active || !isValidSignal(signal)) {
        return false;
    }

    mclog::tagInfo(Tag, "sent simulated raw signal with {} pulses at {} Hz, first {} us", signal.pulses.size(),
                   signal.carrierFrequency, signal.pulses.front().durationUs);
    return true;
}

bool Hal::loadIrRawSignal(std::size_t slot, IrRawSignal& signal)
{
    std::lock_guard<std::mutex> lock(storage_mutex);
    const auto found = stored_signals.find(slot);
    if (found == stored_signals.end()) {
        // Those of a memory prepared before the start, as they come from the receiver.
        const bool stored = slot >= 16 && configuredSignal("CHAIN_CAPTAIN_SIMU_IR_STORED", slot, signal);
        if (stored) {
            signal.carrierFrequency = IrDefaultCarrierFrequency;
        }
        return stored;
    }
    signal = found->second;
    return true;
}

bool Hal::saveIrRawSignal(std::size_t slot, const IrRawSignal& signal)
{
    if (!isValidSignal(signal)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(storage_mutex);
    stored_signals[slot] = signal;
    return true;
}

bool Hal::removeIrRawSignal(std::size_t slot)
{
    std::lock_guard<std::mutex> lock(storage_mutex);
    stored_signals.erase(slot);
    return true;
}
