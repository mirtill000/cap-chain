/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_pet/pet.h>
#include <apps/app_weather/weather_data.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/status_bar/status_bar.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <hal/hal.h>
#include <optional>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace view {

// The first screen: time, date, saved weather and pet. It never uses the network.
class DashboardView {
public:
    enum class Item : std::uint8_t {
        Menu,
        Weather,
        Pet,
    };

    // Called once the selected item covers the screen.
    std::function<void(Item item)> onOpen;

    // Without a color it comes up from below. With one it comes out of that color, which covers the screen.
    void init(Item selected, std::optional<std::uint32_t> transitionColor);
    void handleInput(input::KeyEvent event);
    void update(std::uint32_t now);
    void redraw()
    {
        _dirty = true;
    }
    bool isOpening() const
    {
        return _phase == Phase::Opening;
    }
    Item selected() const
    {
        return _selected;
    }

private:
    enum class Phase : std::uint8_t {
        Showing,
        Ready,
        Opening,
        Opened,
    };

    struct Rectangle {
        float x      = 0.0F;
        float y      = 0.0F;
        float width  = 0.0F;
        float height = 0.0F;
        float radius = 0.0F;
    };

    static Rectangle placeOf(Item item);
    void select(Item item);
    bool refresh();
    void draw();
    void drawClock(lgfx::LGFX_Sprite& canvas, int shift) const;
    void drawWeather(lgfx::LGFX_Sprite& canvas, int shift) const;
    void drawPet(lgfx::LGFX_Sprite& canvas, int shift) const;

    StatusBar _status_bar;
    Item _selected = Item::Menu;
    Phase _phase   = Phase::Showing;
    bool _dirty    = true;
    // Left, top, width and height of the selector.
    std::array<uitk::AnimateValue, 4> _selector;
    // From 0, below the screen, to 1.
    uitk::AnimateValue _entrance;
    // From 0, the selected item, to 1, the whole screen.
    uitk::AnimateValue _cover;
    std::uint32_t _cover_color  = 0;
    bool _covering              = false;
    std::uint32_t _refreshed_at = 0;

    std::string _time;
    std::string _half;
    std::string _date;
    bool _has_place = false;
    std::optional<weather::Forecast> _forecast;
    weather::Outlook _outlook;
    pet::Pet _pet;
};

}  // namespace view
