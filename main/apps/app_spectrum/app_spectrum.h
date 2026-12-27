/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "spectrum.h"

#include <M5GFX.h>
#include <apps/common/key_manager/key_manager.h>
#include <array>
#include <memory>
#include <vector>
#include <cstdint>
#include <mooncake.h>

// The frequencies of the sounds around, or their wave.
class AppSpectrum : public mooncake::AppAbility {
public:
    AppSpectrum();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void draw(std::uint32_t now);
    void drawBars(lgfx::LGFX_Sprite& canvas) const;
    void drawWave(lgfx::LGFX_Sprite& canvas) const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    std::unique_ptr<spectrum::Analyzer> _analyzer;
    std::vector<std::int16_t> _samples;
    // Heights of the bars and of the marks that fall slowly, from 0 to 1.
    std::array<float, spectrum::BandCount> _bars{};
    std::array<float, spectrum::BandCount> _peaks{};
    float _strongest        = 0.0F;
    bool _wave              = false;
    bool _still             = false;
    bool _failed            = false;
    std::uint32_t _drawn_at = 0;
};
