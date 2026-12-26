/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "ir_analysis.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <hal/hal.h>
#include <mooncake.h>

namespace ir_analyzer {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xF0DCF3,
    .surface    = 0xFEF8FF,
    .text       = 0x66356F,
    .secondary  = 0x9A6FA3,
    .accent     = 0xC58AD0,
    .track      = 0xE0C6E5,
};

}  // namespace ir_analyzer

// Shows what the remotes pointed at the device send.
class AppIrAnalyzer : public mooncake::AppAbility {
public:
    AppIrAnalyzer();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    struct Entry {
        IrRawSignal signal;
        ir_analyzer::Analysis analysis;
        int number = 0;
    };

    void listen();
    void draw(std::uint32_t now) const;
    void drawEntry(const Entry& entry) const;
    void drawWave(const IrRawSignal& signal) const;

    std::uint32_t _theme_color = ir_analyzer::Theme.background;
    input::KeyManager _key_manager;
    // The newest first.
    std::deque<Entry> _entries;
    std::size_t _shown      = 0;
    int _count              = 0;
    bool _ready             = false;
    bool _listening         = false;
    std::uint32_t _drawn_at = 0;
};
