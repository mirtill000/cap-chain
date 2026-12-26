/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <mooncake.h>
#include <vector>

namespace noise {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xFFDDB8,
    .surface    = 0xFFF9F1,
    .text       = 0x7E4718,
    .secondary  = 0xAD7A4B,
    .accent     = 0xF0A057,
    .track      = 0xF2CB9F,
};

}  // namespace noise

// How much louder or quieter it is than a moment chosen before. The microphone is not calibrated: no absolute values.
class AppNoise : public mooncake::AppAbility {
public:
    AppNoise();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class State : std::uint8_t {
        // Finding the level to compare with.
        Settling,
        Measuring,
        Failed,
    };

    void start(std::uint32_t now);
    void setReference(std::uint32_t now);
    void sample(std::uint32_t now);
    void draw(std::uint32_t now) const;

    std::uint32_t _theme_color = noise::Theme.background;
    input::KeyManager _key_manager;
    State _state = State::Settling;
    // The oldest first.
    std::vector<float> _samples;
    float _level                = 0.0F;
    float _reference            = 0.0F;
    float _sum                  = 0.0F;
    int _sum_count              = 0;
    std::uint32_t _started_at   = 0;
    std::uint32_t _reference_at = 0;
    std::uint32_t _sampled_at   = 0;
    std::uint32_t _drawn_at     = 0;
};
