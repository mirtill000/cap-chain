/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pages/about_page.h"
#include "pages/add_network_page.h"
#include "pages/checkup.h"
#include "pages/clock_sync.h"
#include "pages/menu_page.h"
#include "pages/rgb_test_page.h"
#include "pages/saved_networks_page.h"
#include "pages/wifi_page.h"
#include "view/menu/action_item.h"
#include "view/menu/menu_view.h"
#include "view/page_transition.h"

#include <apps/app_launcher/shortcut.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/screensaver/controller.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>
#include <vector>

class AppSettings : public mooncake::AppAbility {
public:
    AppSettings();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class DevicePage {
        None,
        Wifi,
        Display,
        Sound,
        DateTime,
        Battery,
        // What the dashboard and the buttons open.
        Home,
        Dashboard,
        Favorites,
        Shortcuts,
        // Screensaver, display off and what wakes it.
        Standby,
        Motion,
        System,
        Checkup,
    };

    enum class NetworkPage {
        None,
        Wifi,
        Add,
        Saved,
    };

    void openRootMenu();
    settings::SettingsPage* activePage();
    void pushPage(std::unique_ptr<settings::SettingsPage> page);
    void beginOpenPage();
    void beginClosePage();
    void finishClosePage();
    void requestDevicePage(DevicePage page);
    void openDevicePage(DevicePage page);
    // The pages, a function for each.
    using Sections = std::vector<settings::view::MenuSection>;
    void buildWifi(Sections& sections);
    void buildDisplay(Sections& sections);
    void buildSound(Sections& sections);
    void buildDateTime(Sections& sections);
    void buildBattery(Sections& sections);
    void buildHome(Sections& sections);
    void buildDashboard(Sections& sections);
    void buildFavorites(Sections& sections);
    void buildShortcuts(Sections& sections);
    void buildStandby(Sections& sections);
    void buildMotion(Sections& sections);
    void buildSystem(Sections& sections);
    void buildCheckup(Sections& sections);
    // An item that opens a page, with a value under its name that is kept up to date.
    using Value = std::function<std::string()>;
    void addPage(settings::view::MenuSection& section, std::string_view label, DevicePage page, Value value);
    void keepValue(settings::view::ActionItem& item, std::size_t depth, Value value);
    void refreshValues(std::size_t depth);
    // It comes back to the page from which it was opened.
    void openApp(const char* name, DevicePage from);
    // False, and a message, when it was not saved.
    bool change(const std::function<void(DeviceSettings&)>& edit);
    bool saved(bool success, const char* what);
    void handleRequests();
    void requestNetworkPage(NetworkPage page);
    void openNetworkPage(NetworkPage page);
    void findShortcuts();
    bool saveTile(std::size_t tile, int choice);
    void openDateTimeEditorPage();
    void openAboutPage();
    void openRgbTestPage();

    std::uint32_t _theme_color = settings::view::DefaultTheme.background;
    input::KeyManager _key_manager;
    screensaver::Controller _screensaver;
    std::unique_ptr<settings::view::MenuView> _menu_view;
    settings::view::PageTransition _page_transition;
    std::vector<std::unique_ptr<settings::SettingsPage>> _page_stack;
    DevicePage _open_device_page_requested   = DevicePage::None;
    NetworkPage _open_network_page_requested = NetworkPage::None;
    bool _active_page_initialized            = false;
    bool _open_date_time_editor_requested    = false;
    bool _open_about_requested               = false;
    settings::ClockSync _clock_sync;
    struct LiveValue {
        // Pages open below it: 0 is the first menu.
        std::size_t depth;
        settings::view::ActionItem* item;
        Value value;
    };
    std::vector<LiveValue> _values;
    std::uint32_t _version_clicked_at = 0;
    int _version_clicks               = 0;
    std::uint32_t _values_at          = 0;
    // To come back from an app.
    int _root_index         = 0;
    DevicePage _resume_page = DevicePage::None;
    std::vector<settings::CheckupPart> _checkup;
    common::Worker _worker;
    std::vector<std::string> _macro_names;
    // Menu items only refer to their text.
    std::vector<launcher::Shortcut> _shortcuts;
    std::vector<std::string> _shortcut_labels;
    std::vector<std::string> _app_names;
    std::vector<std::optional<launcher::Shortcut>> _tiles;
    bool _open_rgb_test_requested = false;
    // An app that has its place here instead of in the menu.
    const char* _open_app_requested              = nullptr;
    bool _power_button_double_click_was_enabled  = true;
    bool _power_button_double_click_guard_active = false;
    bool _preview_screensaver_requested          = false;
    // Set once all buttons are released after a preview starts; the press that
    // opened the preview must not instantly wake it.
    bool _preview_released = false;
};
