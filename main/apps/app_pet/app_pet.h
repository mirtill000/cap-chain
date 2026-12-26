/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pet.h"
#include "pet_draw.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <mooncake.h>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace pet {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xEEE4D2,
    .surface    = 0xFDF9F0,
    .text       = 0x664D30,
    .secondary  = 0x9A8162,
    .accent     = 0xC79F6B,
    .track      = 0xDDCDB2,
};

}  // namespace pet

// A small creature that lives with the clock, also while the app is closed.
class AppPet : public mooncake::AppAbility {
public:
    AppPet();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Act : std::uint8_t {
        None,
        Eat,
        Play,
        Hatch,
        Refuse,
    };

    void press(std::uint32_t now);
    void begin(Act act, std::string message, std::uint32_t now);
    void save();
    pet::Pose pose(std::uint32_t now) const;
    void draw(std::uint32_t now);
    void drawMeters() const;
    void drawButtons();

    std::uint32_t _theme_color = pet::Theme.background;
    input::KeyManager _key_manager;
    pet::Pet _pet;
    Act _act = Act::None;
    std::string _message;
    int _selected             = 0;
    std::uint32_t _act_at     = 0;
    std::uint32_t _message_at = 0;
    std::uint32_t _lived_at   = 0;
    std::uint32_t _drawn_at   = 0;
    uitk::AnimateValue _selector_x;
};
