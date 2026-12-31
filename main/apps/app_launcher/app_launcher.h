/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "clock_check.h"
#include "folders.h"
#include "held_apps.h"
#include "shortcut.h"
#include "view/dashboard.h"
#include "view/view.h"
#include <apps/common/screensaver/controller.h>
#include <array>
#include <memory>
#include <mooncake_templates.h>
#include <optional>
#include <string>
#include <vector>

class AppLauncher : public mooncake::templates::AppLauncherBase {
public:
    void onLauncherCreate() override;
    void onLauncherOpen() override;
    void onLauncherRunning() override;
    void onLauncherSleeping() override;
    void onLauncherClose() override;
    void onLauncherDestroy() override;

private:
    void _create_view(std::optional<std::uint32_t> transitionColor = std::nullopt);
    void _create_dashboard(view::DashboardView::Item selected,
                           std::optional<std::uint32_t> transitionColor = std::nullopt);
    // The screen from which the last app was opened.
    void _create_screen();
    void _handle_click(int appId);
    void _update_dashboard(std::uint32_t now, input::KeyEvent event);
    // Returns whether a button has been down for long enough. The display can be asleep, or show a screensaver.
    bool _read_hold(std::uint32_t now, bool fromSleep);
    void _open_held(const std::string& app);
    // Opens the app of a button that stays down.
    void _update_hold(std::uint32_t now);
    int _dashboard_app(view::DashboardView::Item item);
    // The name stays in the memory of a crash.
    bool openApp(int app);
    int _find_app(const std::string& name);
    std::vector<view::ShortcutTile> _shortcut_tiles();
    std::uint32_t _app_color(int appId);
    void _update_folder();
    void _toggle_favorite(int appId);
    std::vector<mooncake::AppProps_t> _items();

    std::unique_ptr<view::LauncherView> _view;
    // Used by the dashboard, which stops it.
    weather::ForecastUpdate _forecast_update;
    launcher::ClockCheck _clock_check;
    // The first screen, in place of the carousel. Home goes back to it.
    std::unique_ptr<view::DashboardView> _dashboard;
    // Those of the tiles, in order.
    std::vector<launcher::Shortcut> _shortcuts;
    bool _on_dashboard      = true;
    bool _dashboard_to_open = false;
    std::optional<view::DashboardView::Item> _dashboard_item;
    launcher::HeldApps _held_apps;
    launcher::HeldKey _held_key;
    // The button went down while the display was asleep.
    bool _hold_from_sleep = false;
    bool _was_asleep      = false;
    int _held_app         = -1;
    // Of the app opened by a button, to come back from it.
    std::optional<std::uint32_t> _held_color;
    input::KeyManager _key_manager;
    screensaver::Controller _screensaver;
    std::uint32_t _last_input_poll = 0;
    std::uint32_t _used_at         = 0;
    // An app was closed with the display off, that stays off.
    bool _left_in_the_dark = false;
    // The colors that are shown.
    bool _night = false;

    // Folders are carousels inside the launcher, so a closed app returns to the
    // folder it was opened from. Switching waits until the view has finished updating.
    std::optional<launcher::Folder> _folder;
    std::optional<launcher::Folder> _folder_to_open;
    bool _folder_to_leave = false;
    int _root_index       = -1;
    // Each folder opens again where it was left.
    std::array<int, launcher::FolderCount> _folder_indexes{};

    int& _index();

#ifdef ESP_PLATFORM
    // Boot transition: the HAL shows a splash with the backlight off, then the
    // first launcher open fades the backlight up to the configured brightness,
    // holds the splash briefly, and finally builds the launcher UI.
    bool _boot_splash_pending      = true;
    bool _boot_fading              = false;
    bool _boot_holding             = false;
    int _boot_fade_target          = 0;
    std::uint32_t _boot_fade_start = 0;
    std::uint32_t _boot_hold_start = 0;
#endif
};
