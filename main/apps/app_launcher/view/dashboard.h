/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <M5GFX.h>
#include <apps/app_pet/pet.h>
#include <apps/app_launcher/macro_runner.h>
#include <apps/app_launcher/shortcut.h>
#include <apps/app_weather/forecast_update.h>
#include <apps/app_weather/weather_data.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/status_bar/status_bar.h>
#include <array>
#include <assets/gfx_image.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <hal/hal.h>
#include <optional>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace view {

// What opens or runs from the right tile.
struct ShortcutTile {
    launcher::Shortcut shortcut;
    // Of the app, or of Remotes for a macro.
    std::uint32_t color         = 0;
    const gfx_image_dsc_t* icon = nullptr;
};

// The first screen: time, date, weather and a tile chosen in Settings. It uses the network only to update an old
// forecast, when its tile stays selected.
class DashboardView {
public:
    enum class Item : std::uint8_t {
        Menu,
        Weather,
        Shortcut,
    };

    // Called once the selected item covers the screen.
    std::function<void(Item item)> onOpen;

    // Without a color it comes up from below. With one it comes out of that color, which covers the screen.
    // The update outlives the view, to remember when it was done.
    void init(Item selected, std::optional<std::uint32_t> transitionColor, ShortcutTile tile,
              weather::ForecastUpdate& forecastUpdate);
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
    // A macro or an update is going on.
    bool isWorking() const;
    ~DashboardView();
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
    void drawMissed(lgfx::LGFX_Sprite& canvas) const;
    void drawClock(lgfx::LGFX_Sprite& canvas, int shift) const;
    void drawWeather(lgfx::LGFX_Sprite& canvas, int shift) const;
    void drawShortcut(lgfx::LGFX_Sprite& canvas, int shift) const;
    void shrinkIcon();
    void drawMacro(lgfx::LGFX_Sprite& canvas, int y) const;
    void updateWeather(std::uint32_t now);
    std::string nameOf(Item item) const;
    std::uint32_t colorOf(Item item) const;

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
    // An alarm that nobody heard, until Home or its app.
    std::string _missed;
    std::optional<weather::Place> _place;
    std::optional<weather::Forecast> _forecast;
    weather::Outlook _outlook;
    weather::ForecastUpdate* _update = nullptr;
    // Each time the tile is selected there is one attempt.
    bool _tried                = false;
    std::uint32_t _selected_at = 0;
    std::string _weather_note;
    ShortcutTile _tile;
    // The icon of the app, half as large.
    std::vector<lgfx::swap565_t> _icon;
    launcher::MacroRunner _macro;
    pet::Pet _pet;
};

}  // namespace view
