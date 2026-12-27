/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pitch.h"

#include <M5GFX.h>
#include <apps/common/key_manager/key_manager.h>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include <cstdint>
#include <mooncake.h>

// Tunes an instrument with the microphone.
class AppTuner : public mooncake::AppAbility {
public:
    AppTuner();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void listen(std::uint32_t now);
    void draw();
    void drawGauge(lgfx::LGFX_Sprite& canvas, std::uint32_t background, bool tuned) const;
    void drawStrings(lgfx::LGFX_Sprite& canvas, std::uint32_t background) const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    std::unique_ptr<tuner::PitchFinder> _finder;
    std::vector<std::int16_t> _samples;
    // The last ones, of which the middle one is used.
    std::array<float, 5> _found{};
    std::size_t _found_count = 0;
    std::optional<tuner::Note> _note;
    float _hertz               = 0.0F;
    float _needle              = 0.0F;
    std::size_t _string        = 0;
    std::size_t _kind          = 0;
    std::size_t _tuning        = 0;
    bool _failed               = false;
    std::uint32_t _heard_at    = 0;
    std::uint32_t _listened_at = 0;
    // Longest search of a note, for the log.
    std::uint32_t _slowest = 0;
};
