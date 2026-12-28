/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_settings.h"

#include "pages/date_time_editor_page.h"
#include "time_zones.h"
#include "view/menu/action_item.h"
#include "view/menu/roller_item.h"
#include "view/menu/segmented_item.h"
#include "view/menu/slider_item.h"
#include "view/menu/switch_item.h"

#include <algorithm>
#include <apps/app_launcher/favorites.h>
#include <apps/app_launcher/folders.h>
#include <apps/app_launcher/next_app.h>
#include <apps/app_launcher/held_apps.h>
#include <apps/app_remotes/remote_book.h>
#include <array>
#include <apps/common/audio/audio.h>
#include <apps/common/night/night.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/screensaver/screensaver.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr std::array<std::string_view, launcher::MaximumShortcuts> TileLabels = {"Tile 1", "Tile 2", "Tile 3",
                                                                                 "Tile 4", "Tile 5", "Tile 6"};

struct ScreenOffTime {
    std::string_view label;
    int seconds = 0;
};

constexpr std::array<ScreenOffTime, 5> ScreenOffTimes = {{
    {"Never", 0},
    {"1 min", 60},
    {"2 min", 120},
    {"5 min", 300},
    {"10 min", 600},
}};

std::vector<std::string_view> timeZoneLabels()
{
    std::vector<std::string_view> labels;
    labels.reserve(settings::TimeZones.size());
    for (const auto& option : settings::TimeZones) {
        labels.push_back(option.label);
    }
    return labels;
}

int timeZoneIndex(std::string_view value)
{
    for (std::size_t index = 0; index < settings::TimeZones.size(); ++index) {
        if (settings::TimeZones[index].value == value) {
            return static_cast<int>(index);
        }
    }
    return timeZoneIndex("UTC0");
}

const settings::TimeZone& timeZoneOption(int index)
{
    return settings::TimeZones[static_cast<std::size_t>(
        std::clamp(index, 0, static_cast<int>(settings::TimeZones.size()) - 1))];
}

}  // namespace

AppSettings::AppSettings()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Settings";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_settings);
    app_info.userData = &_theme_color;
}

void AppSettings::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppSettings::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _power_button_double_click_was_enabled  = GetHAL().isPowerButtonDoubleClickEnabled();
    _power_button_double_click_guard_active = GetHAL().setPowerButtonDoubleClickEnabled(false);
    if (!_power_button_double_click_guard_active) {
        mclog::tagWarn(getAppInfo().name, "failed to disable power button double-click shutdown");
    }

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _theme_color = settings::view::currentTheme().background;
    openRootMenu();

    // For the tiles of the dashboard.
    auto names = std::make_shared<std::vector<std::string>>();
    _worker.post(
        [names]() {
            remotes::Book book;
            remotes::loadBook(book);
            for (const auto& macro : book.macros) {
                names->push_back(macro.name);
            }
            return true;
        },
        [this, names](bool) { _macro_names = std::move(*names); });
}

void AppSettings::onRunning()
{
    _worker.poll();
    const input::KeyEvent event      = _key_manager.update();
    const std::uint32_t current_time = GetHAL().millis();

    if (_screensaver.active()) {
        screen_off::stayOn();
        // Ignore the held button that opened the preview; wait for a full
        // release before any press counts as a wake.
        if (!_preview_released) {
            const bool any_held = GetHAL().btnPwr.isPressed() || GetHAL().btnA.isPressed() ||
                                  GetHAL().btnB.isPressed() || GetHAL().btnC.isPressed();
            if (event == input::KeyEvent::None && !any_held) {
                _preview_released = true;
            }
        }
        const bool activity =
            _preview_released && (event != input::KeyEvent::None || GetHAL().btnPwr.isPressed() ||
                                  GetHAL().btnA.isPressed() || GetHAL().btnB.isPressed() || GetHAL().btnC.isPressed());
        if (_screensaver.update(current_time, activity)) {
            if (!_screensaver.active()) {
                // The wake press is consumed; restore the page behind the preview.
                if (auto* page = activePage(); page != nullptr) {
                    page->redraw();
                } else if (_menu_view != nullptr) {
                    _menu_view->redraw();
                }
            }
            return;
        }
    }

    if (_page_transition.active()) {
        const auto completed_direction = _page_transition.update(current_time);
        if (completed_direction == settings::view::PageTransition::Direction::Push) {
            if (!_active_page_initialized) {
                activePage()->init();
                _active_page_initialized = true;
            }
        } else if (completed_direction == settings::view::PageTransition::Direction::Pop) {
            finishClosePage();
        }
        return;
    }

    if (auto* page = activePage(); page != nullptr) {
        page->handleInput(event);
        page->update(current_time);

        if (_preview_screensaver_requested) {
            _preview_screensaver_requested = false;
            _preview_released              = false;
            _screensaver.preview(current_time);
            return;
        }
        if (_open_date_time_editor_requested) {
            openDateTimeEditorPage();
            return;
        }
        if (page->result() != settings::SettingsPageResult::Active) {
            beginClosePage();
        }
        return;
    }

    if (_menu_view != nullptr) {
        if (event == input::KeyEvent::Previous || event == input::KeyEvent::Next ||
            event == input::KeyEvent::PreviousRepeat || event == input::KeyEvent::NextRepeat ||
            event == input::KeyEvent::Home) {
            _version_clicks = 0;
        }
        if (!_menu_view->handleInput(event) && event == input::KeyEvent::Home) {
            close();
            return;
        }
        _menu_view->update(current_time);
    } else if (event == input::KeyEvent::Home) {
        close();
        return;
    }

    if (_open_device_page_requested == DevicePage::Dashboard && _worker.busy()) {
        // The names of the macros are about to arrive.
    } else if (_open_device_page_requested != DevicePage::None) {
        openDevicePage(_open_device_page_requested);
    } else if (_open_network_page_requested != NetworkPage::None) {
        openNetworkPage(_open_network_page_requested);
    } else if (_open_about_requested) {
        openAboutPage();
    }
    if (_open_app_requested != nullptr) {
        // It comes back here.
        launcher::openNext(std::exchange(_open_app_requested, nullptr), getAppInfo().name);
        close();
        return;
    }
    if (_open_rgb_test_requested) {
        openRgbTestPage();
    }
}

void AppSettings::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _worker.detach();
    _page_stack.clear();
    _menu_view.reset();
    _page_transition.reset();
    _screensaver.reset(GetHAL().millis());
    _preview_screensaver_requested = false;
    GetHAL().setGfxPresentSuppressed(false);
    _open_device_page_requested      = DevicePage::None;
    _open_network_page_requested     = NetworkPage::None;
    _active_page_initialized         = false;
    _open_date_time_editor_requested = false;
    _open_about_requested            = false;
    _open_app_requested              = nullptr;
    _open_rgb_test_requested         = false;
    if (_power_button_double_click_guard_active) {
        if (!GetHAL().setPowerButtonDoubleClickEnabled(_power_button_double_click_was_enabled)) {
            mclog::tagWarn(getAppInfo().name, "failed to restore power button double-click shutdown");
        }
        _power_button_double_click_guard_active = false;
    }
}

void AppSettings::openRootMenu()
{
    _version_clicks = 0;
    using settings::view::ActionItem;
    using settings::view::MenuSection;

    std::vector<MenuSection> sections;
    auto& device = sections.emplace_back("Device");
    device.addItem<ActionItem>("Display", [this]() { requestDevicePage(DevicePage::Display); });
    device.addItem<ActionItem>("Sound", [this]() { requestDevicePage(DevicePage::Sound); });
    device.addItem<ActionItem>("Battery", [this]() { requestDevicePage(DevicePage::Battery); });
    device.addItem<ActionItem>("Date & Time", [this]() { requestDevicePage(DevicePage::DateTime); });

    auto& menu = sections.emplace_back("Menu");
    menu.addItem<ActionItem>("Dashboard", [this]() { requestDevicePage(DevicePage::Dashboard); });
    menu.addItem<ActionItem>("Favorites", [this]() { requestDevicePage(DevicePage::Favorites); });
    menu.addItem<ActionItem>("Shortcuts", [this]() { requestDevicePage(DevicePage::Shortcuts); });

    auto& wifi = sections.emplace_back("Wi-Fi");
    wifi.addItem<ActionItem>("Configure Wi-Fi", [this]() { requestNetworkPage(NetworkPage::Wifi); });
    wifi.addItem<ActionItem>("Add network", [this]() { requestNetworkPage(NetworkPage::Add); });
    wifi.addItem<ActionItem>("Saved networks", [this]() { requestNetworkPage(NetworkPage::Saved); });

    auto& hardware = sections.emplace_back("Hardware Test");
    hardware.addItem<ActionItem>("RGB Test", [this]() { _open_rgb_test_requested = true; });
    hardware.addItem<ActionItem>("Motion Test", [this]() { _open_app_requested = "Motion Test"; });
    hardware.addItem<ActionItem>("I2C Scan", [this]() { _open_app_requested = "I2C Scan"; });

    auto& system      = sections.emplace_back("System");
    _capitano_version = "Capitano " + GetHAL().otaCurrentVersion();
    system.addItem<ActionItem>("Update", [this]() { _open_app_requested = "Update"; });
    system.addItem<ActionItem>("Check-up", [this]() { requestDevicePage(DevicePage::Checkup); });
    system.addItem<ActionItem>(_capitano_version, [this]() {
        const auto now = GetHAL().millis();
        if (now - _version_clicked_at > 900) _version_clicks = 0;
        _version_clicked_at = now;
        if (++_version_clicks == 5) {
            _version_clicks       = 0;
            _open_about_requested = true;
        }
    });

    _menu_view = std::make_unique<settings::view::MenuView>();
    _menu_view->init(std::move(sections));
}

settings::SettingsPage* AppSettings::activePage()
{
    return _page_stack.empty() ? nullptr : _page_stack.back().get();
}

void AppSettings::pushPage(std::unique_ptr<settings::SettingsPage> page)
{
    if (page == nullptr) {
        return;
    }

    _page_stack.push_back(std::move(page));
    beginOpenPage();
}

void AppSettings::beginOpenPage()
{
    auto* page = activePage();
    if (page == nullptr) {
        return;
    }

    _active_page_initialized = false;
    if (!_page_transition.captureRoot()) {
        mclog::tagWarn(getAppInfo().name, "page transition buffers unavailable, switching directly");
        page->init();
        _active_page_initialized = true;
        return;
    }

    if (page->transitionSurface() == settings::TransitionSurface::Snapshot) {
        GetHAL().setGfxPresentSuppressed(true);
        page->init();
        _active_page_initialized = true;
        GetHAL().setGfxPresentSuppressed(false);
        if (!_page_transition.capturePage()) {
            mclog::tagWarn(getAppInfo().name, "failed to capture page transition target");
            GetHAL().presentGfx();
            return;
        }
    }
    _page_transition.beginPush(page->transitionSurface(), page->transitionBackgroundColor());
}

void AppSettings::beginClosePage()
{
    auto* closing_page = activePage();
    if (!_active_page_initialized || closing_page == nullptr) {
        finishClosePage();
        return;
    }

    if (!_page_transition.capturePage()) {
        finishClosePage();
        return;
    }

    GetHAL().setGfxPresentSuppressed(true);
    bool parent_rendered = false;
    if (_page_stack.size() > 1) {
        parent_rendered = _page_stack[_page_stack.size() - 2]->redraw();
    } else if (_menu_view != nullptr) {
        _menu_view->redraw();
        parent_rendered = true;
    }
    const bool parent_captured = parent_rendered && _page_transition.captureRoot();
    GetHAL().setGfxPresentSuppressed(false);

    if (!parent_captured) {
        mclog::tagWarn(getAppInfo().name, "failed to capture page transition parent");
        finishClosePage();
        return;
    }
    _page_transition.beginPop(closing_page->transitionBackgroundColor());
}

void AppSettings::finishClosePage()
{
    if (!_page_stack.empty()) {
        _page_stack.pop_back();
    }
    _active_page_initialized = !_page_stack.empty();

    if (auto* page = activePage(); page != nullptr) {
        if (!page->redraw()) {
            mclog::tagWarn(getAppInfo().name, "parent page does not support redraw");
        }
    } else if (_menu_view != nullptr) {
        _menu_view->redraw();
    }
}

void AppSettings::requestDevicePage(DevicePage page)
{
    if (_menu_view != nullptr) {
        _open_device_page_requested = page;
    }
}

void AppSettings::requestNetworkPage(NetworkPage page)
{
    if (_menu_view != nullptr) {
        _open_network_page_requested = page;
    }
}

void AppSettings::openNetworkPage(NetworkPage page)
{
    _open_network_page_requested = NetworkPage::None;
    if (page == NetworkPage::None) {
        return;
    }

    switch (page) {
        case NetworkPage::Add:
            pushPage(std::make_unique<settings::AddNetworkPage>());
            break;
        case NetworkPage::Saved:
            pushPage(std::make_unique<settings::SavedNetworksPage>());
            break;
        default:
            pushPage(std::make_unique<settings::WifiPage>());
            break;
    }
}

void AppSettings::openDevicePage(DevicePage page)
{
    using settings::view::ActionItem;
    using settings::view::MenuSection;
    using settings::view::RollerItem;
    using settings::view::SegmentedItem;
    using settings::view::SliderItem;
    using settings::view::SwitchItem;

    _open_device_page_requested           = DevicePage::None;
    const DeviceSettings current_settings = GetHAL().deviceSettings();
    std::vector<MenuSection> sections;

    switch (page) {
        case DevicePage::Display: {
            auto& display = sections.emplace_back("Display");
            display.addItem<SliderItem>(
                "Brightness", current_settings.backlightBrightness, 10, 100, 5,
                [this](int brightness) {
                    if (!GetHAL().setBackLightBrightness(brightness)) {
                        mclog::tagError(getAppInfo().name, "failed to preview brightness: {}", brightness);
                    }
                },
                [this](int brightness) {
                    const int saved_brightness        = GetHAL().deviceSettings().backlightBrightness;
                    DeviceSettings next_settings      = GetHAL().deviceSettings();
                    next_settings.backlightBrightness = brightness;
                    if (!GetHAL().saveDeviceSettings(next_settings)) {
                        mclog::tagError(getAppInfo().name, "failed to save brightness");
                        GetHAL().setBackLightBrightness(saved_brightness);
                        return false;
                    }
                    return true;
                },
                [this](int brightness) {
                    if (!GetHAL().setBackLightBrightness(brightness)) {
                        mclog::tagError(getAppInfo().name, "failed to restore brightness: {}", brightness);
                    }
                });
            display.addItem<SegmentedItem>(
                "Rotation", std::vector<std::string_view>{"0", "90", "180", "270"}, current_settings.displayRotation,
                false, SegmentedItem::ChangedCallback{}, [this](int rotation) -> bool {
                    const int saved_rotation = GetHAL().deviceSettings().displayRotation;
                    if (!GetHAL().setDisplayRotation(rotation)) {
                        mclog::tagError(getAppInfo().name, "failed to apply display rotation: {}", rotation);
                        return false;
                    }

                    DeviceSettings next_settings  = GetHAL().deviceSettings();
                    next_settings.displayRotation = rotation;
                    if (!GetHAL().saveDeviceSettings(next_settings)) {
                        mclog::tagError(getAppInfo().name, "failed to save display rotation");
                        GetHAL().setDisplayRotation(saved_rotation);
                        return false;
                    }
                    return true;
                });
            std::vector<std::string_view> saver_labels;
            int selected_saver = 0;
            const auto& savers = screensaver::registry();
            for (std::size_t index = 0; index < savers.size(); ++index) {
                saver_labels.push_back(savers[index].label);
                if (savers[index].id == current_settings.screensaver) {
                    selected_saver = static_cast<int>(index);
                }
            }
            display.addItem<RollerItem>("Screensaver", std::move(saver_labels), selected_saver, false,
                                        RollerItem::ChangedCallback{}, [this](int index) {
                                            DeviceSettings next_settings = GetHAL().deviceSettings();
                                            next_settings.screensaver =
                                                screensaver::registry()[static_cast<std::size_t>(index)].id;
                                            if (!GetHAL().saveDeviceSettings(next_settings)) {
                                                mclog::tagError(getAppInfo().name, "failed to save screensaver");
                                                return false;
                                            }
                                            return true;
                                        });
            int selected_time = 0;
            for (std::size_t index = 0; index < ScreenOffTimes.size(); ++index) {
                if (ScreenOffTimes[index].seconds <= current_settings.screenOffSeconds) {
                    selected_time = static_cast<int>(index);
                }
            }
            std::vector<std::string_view> time_labels;
            for (const auto& time : ScreenOffTimes) {
                time_labels.push_back(time.label);
            }
            display.addItem<RollerItem>("Screen Off", std::move(time_labels), selected_time, false,
                                        RollerItem::ChangedCallback{}, [this](int index) {
                                            DeviceSettings next_settings = GetHAL().deviceSettings();
                                            next_settings.screenOffSeconds =
                                                ScreenOffTimes[static_cast<std::size_t>(index)].seconds;
                                            if (!GetHAL().saveDeviceSettings(next_settings)) {
                                                mclog::tagError(getAppInfo().name, "failed to save the screen time");
                                                return false;
                                            }
                                            return true;
                                        });
            display.addItem<RollerItem>(
                "Night Mode", std::vector<std::string_view>(std::begin(night::Names), std::end(night::Names)),
                static_cast<int>(night::mode()), false, RollerItem::ChangedCallback{}, [this](int index) {
                    if (!night::setMode(static_cast<night::Mode>(index))) {
                        mclog::tagError(getAppInfo().name, "failed to save the night mode");
                        return false;
                    }
                    return true;
                });
            // The first press does nothing with the display off or under the screensaver.
            display.addItem<SwitchItem>("Pocket Lock", screen_off::isPocketLocked(), [this](bool enabled) {
                if (!screen_off::setPocketLocked(enabled)) {
                    mclog::tagError(getAppInfo().name, "failed to save the pocket lock");
                    return false;
                }
                return true;
            });
            display.addItem<ActionItem>("Preview Screensaver", [this]() { _preview_screensaver_requested = true; });
            break;
        }
        case DevicePage::Sound: {
            auto& sound = sections.emplace_back("Sound");
            sound.addItem<SliderItem>(
                "Volume", current_settings.speakerVolume, 0, 100, 5,
                [this](int volume) {
                    if (!GetHAL().setSpeakerVolume(volume)) {
                        mclog::tagError(getAppInfo().name, "failed to preview volume: {}", volume);
                    }
                },
                [this](int volume) {
                    const int saved_volume       = GetHAL().deviceSettings().speakerVolume;
                    DeviceSettings next_settings = GetHAL().deviceSettings();
                    next_settings.speakerVolume  = volume;
                    if (!GetHAL().saveDeviceSettings(next_settings)) {
                        mclog::tagError(getAppInfo().name, "failed to save volume");
                        GetHAL().setSpeakerVolume(saved_volume);
                        return false;
                    }
                    return true;
                },
                [this](int volume) {
                    if (!GetHAL().setSpeakerVolume(volume)) {
                        mclog::tagError(getAppInfo().name, "failed to restore volume: {}", volume);
                    }
                });
            sound.addItem<SwitchItem>("Key Sounds", current_settings.buttonSfxEnabled, [this](bool enabled) {
                DeviceSettings next_settings   = GetHAL().deviceSettings();
                next_settings.buttonSfxEnabled = enabled;
                if (!GetHAL().saveDeviceSettings(next_settings)) {
                    mclog::tagError(getAppInfo().name, "failed to save button sounds");
                    return false;
                }
                if (enabled) {
                    audio::play_ui_sfx(audio::UiSfx::Confirm);
                }
                return true;
            });
            break;
        }
        case DevicePage::Battery: {
            auto& battery = sections.emplace_back("Battery");
            battery.addItem<SwitchItem>("Power Save", power_save::enabled(), [this](bool enabled) {
                if (!power_save::setEnabled(enabled)) {
                    mclog::tagError(getAppInfo().name, "failed to save the power saving");
                    return false;
                }
                return true;
            });
            std::vector<std::string_view> labels;
            for (const auto& time : power_save::PowerOffTimes) {
                labels.push_back(time.label);
            }
            battery.addItem<RollerItem>("Power Off", std::move(labels), power_save::powerOffTime(), false,
                                        RollerItem::ChangedCallback{}, [this](int index) {
                                            if (!power_save::setPowerOffTime(index)) {
                                                mclog::tagError(getAppInfo().name, "failed to save the power off");
                                                return false;
                                            }
                                            return true;
                                        });
            _last_standby = power_save::lastStandby();
            if (!_last_standby.empty()) {
                sections.emplace_back("Last standby").addItem<ActionItem>(_last_standby);
            }
            break;
        }
        case DevicePage::Checkup: {
            _checkup = settings::checkup();
            for (const auto& part : _checkup) {
                auto& section = sections.emplace_back(part.title);
                for (const auto& line : part.lines) {
                    section.addItem<ActionItem>(line);
                }
            }
            break;
        }
        case DevicePage::Dashboard: {
            auto& dashboard = sections.emplace_back("Dashboard");
            findShortcuts();
            const auto saved = launcher::loadShortcuts();
            _tiles.assign(saved.begin(), saved.end());
            // The empty ones can be anywhere until the page is left.
            for (std::size_t tile = 0; tile < launcher::MaximumShortcuts; ++tile) {
                std::vector<std::string_view> labels = {"Empty"};
                int selected                         = 0;
                for (std::size_t index = 0; index < _shortcuts.size(); ++index) {
                    labels.push_back(_shortcut_labels[index]);
                    if (tile < _tiles.size() && _shortcuts[index] == *_tiles[tile]) {
                        selected = static_cast<int>(index) + 1;
                    }
                }
                dashboard.addItem<RollerItem>(TileLabels[tile], std::move(labels), selected, true,
                                              RollerItem::ChangedCallback{},
                                              [this, tile](int index) { return saveTile(tile, index); });
            }
            break;
        }
        case DevicePage::Shortcuts: {
            constexpr std::array<std::string_view, launcher::HeldKeyCount> Labels = {"Hold PREV", "Hold OK",
                                                                                     "Hold NEXT"};

            auto& shortcuts = sections.emplace_back("Shortcuts");
            const auto held = launcher::loadHeldApps();
            _app_names.clear();
            for (const auto& app : mooncake::GetMooncake().getAllAppProps()) {
                if (app.info.icon != nullptr) {
                    _app_names.push_back(app.info.name);
                }
            }
            for (std::size_t key = 0; key < Labels.size(); ++key) {
                std::vector<std::string_view> labels = {"Nothing"};
                labels.insert(labels.end(), _app_names.begin(), _app_names.end());
                const auto found   = std::find(_app_names.begin(), _app_names.end(), held.names[key]);
                const int selected = found == _app_names.end() ? 0 : static_cast<int>(found - _app_names.begin()) + 1;
                shortcuts.addItem<RollerItem>(
                    Labels[key], std::move(labels), selected, true, RollerItem::ChangedCallback{},
                    [this, key](int index) {
                        auto apps       = launcher::loadHeldApps();
                        apps.names[key] = index > 0 ? _app_names[static_cast<std::size_t>(index - 1)] : std::string{};
                        if (!launcher::saveHeldApps(apps)) {
                            mclog::tagError(getAppInfo().name, "failed to save the shortcuts");
                            return false;
                        }
                        return true;
                    });
            }
            shortcuts.addItem<SwitchItem>("In standby", held.asleep, [this](bool enabled) {
                auto apps   = launcher::loadHeldApps();
                apps.asleep = enabled;
                if (!launcher::saveHeldApps(apps)) {
                    mclog::tagError(getAppInfo().name, "failed to save the shortcuts");
                    return false;
                }
                return true;
            });
            break;
        }
        case DevicePage::Favorites: {
            const auto favorites = launcher::loadFavorites();
            _app_names.clear();
            // Those of the main carousel come first, those of Settings last.
            std::vector<std::pair<std::string_view, std::vector<std::string>>> groups;
            for (std::size_t folder = 0; folder <= launcher::FolderCount; ++folder) {
                groups.push_back({launcher::folderName(static_cast<launcher::Folder>(folder)), {}});
            }
            for (const auto& app : mooncake::GetMooncake().getAllAppProps()) {
                if (app.info.icon != nullptr && app.info.name != getAppInfo().name) {
                    const auto folder = launcher::folderOf(app.appID);
                    groups[folder ? static_cast<std::size_t>(*folder) : 0].second.push_back(app.info.name);
                }
            }
            // Before the items, which only refer to the names.
            for (const auto& group : groups) {
                _app_names.insert(_app_names.end(), group.second.begin(), group.second.end());
            }
            std::size_t next = 0;
            for (const auto& group : groups) {
                auto& section = sections.emplace_back(group.first);
                for (std::size_t count = group.second.size(); count > 0; --count) {
                    const std::string& name = _app_names[next++];
                    const bool chosen       = std::find(favorites.begin(), favorites.end(), name) != favorites.end();
                    section.addItem<SwitchItem>(name, chosen, [this, &name](bool favorite) {
                        if (!launcher::setFavorite(name, favorite)) {
                            mclog::tagError(getAppInfo().name, "failed to save the favorites");
                            return false;
                        }
                        return true;
                    });
                }
            }
            break;
        }
        case DevicePage::DateTime: {
            auto& date_time = sections.emplace_back("Date & Time");
            date_time.addItem<ActionItem>("Set Date & Time", [this]() { _open_date_time_editor_requested = true; });
            date_time.addItem<RollerItem>("Time Zone", timeZoneLabels(), timeZoneIndex(current_settings.timezone), true,
                                          RollerItem::ChangedCallback{}, [this](int index) -> bool {
                                              const auto& option             = timeZoneOption(index);
                                              const std::string old_timezone = GetHAL().deviceSettings().timezone;
                                              if (!GetHAL().setTimezone(option.value)) {
                                                  mclog::tagError(getAppInfo().name, "failed to apply timezone: {}",
                                                                  option.value);
                                                  return false;
                                              }

                                              DeviceSettings next_settings = GetHAL().deviceSettings();
                                              next_settings.timezone       = option.value;
                                              if (!GetHAL().saveDeviceSettings(next_settings)) {
                                                  mclog::tagError(getAppInfo().name, "failed to save timezone");
                                                  GetHAL().setTimezone(old_timezone);
                                                  return false;
                                              }
                                              return true;
                                          });
            date_time.addItem<SwitchItem>("Use 24-Hour Clock", current_settings.use24HourClock, [this](bool enabled) {
                DeviceSettings next_settings = GetHAL().deviceSettings();
                next_settings.use24HourClock = enabled;
                if (!GetHAL().saveDeviceSettings(next_settings)) {
                    mclog::tagError(getAppInfo().name, "failed to save clock format");
                    return false;
                }
                return true;
            });
            date_time.addItem<SwitchItem>(
                "Automatic Wi-Fi Time Sync", current_settings.autoTimeSync, [this](bool enabled) {
                    DeviceSettings next_settings = GetHAL().deviceSettings();
                    next_settings.autoTimeSync   = enabled;
                    if (!GetHAL().saveDeviceSettings(next_settings)) {
                        mclog::tagError(getAppInfo().name, "failed to save automatic time synchronization");
                        return false;
                    }
                    if (enabled && !settings::hasTimeZone()) {
                        ::view::pop_a_toast("Choose the time zone", ::view::ToastType::Warning);
                    }
                    return true;
                });
            break;
        }
        case DevicePage::None:
            return;
    }

    pushPage(std::make_unique<settings::MenuPage>(std::move(sections)));
}

// The first choice is no tile.
bool AppSettings::saveTile(std::size_t tile, int choice)
{
    _tiles.resize(std::max(_tiles.size(), tile + 1));
    _tiles[tile].reset();
    if (choice > 0) {
        _tiles[tile] = _shortcuts[static_cast<std::size_t>(choice - 1)];
    }
    std::vector<launcher::Shortcut> saved;
    for (const auto& shortcut : _tiles) {
        if (shortcut) {
            saved.push_back(*shortcut);
        }
    }
    if (!launcher::saveShortcuts(saved)) {
        mclog::tagError(getAppInfo().name, "failed to save the tiles");
        return false;
    }
    return true;
}

// The special tiles, the macros of Remotes and the apps.
void AppSettings::findShortcuts()
{
    using launcher::Shortcut;
    _shortcuts = {{Shortcut::Kind::Weather, {}}, {Shortcut::Kind::Alarm, {}}, {Shortcut::Kind::Pet, {}}};
    for (const auto& name : _macro_names) {
        _shortcuts.push_back({Shortcut::Kind::Macro, name});
    }
    for (const auto& app : mooncake::GetMooncake().getAllAppProps()) {
        // The launcher has no icon. Weather and Pet have their own tiles, and Settings is in the menu.
        const auto& name = app.info.name;
        if (app.info.icon != nullptr && name != "Pet" && name != "Weather" && name != getAppInfo().name) {
            _shortcuts.push_back({Shortcut::Kind::App, name});
        }
    }
    _shortcut_labels.clear();
    for (const auto& shortcut : _shortcuts) {
        switch (shortcut.kind) {
            case Shortcut::Kind::Weather:
                _shortcut_labels.push_back("Weather");
                break;
            case Shortcut::Kind::Alarm:
                _shortcut_labels.push_back("Next alarm");
                break;
            case Shortcut::Kind::Pet:
                _shortcut_labels.push_back("Pet");
                break;
            case Shortcut::Kind::Macro:
                _shortcut_labels.push_back("Macro: " + shortcut.name);
                break;
            case Shortcut::Kind::App:
                _shortcut_labels.push_back(shortcut.name);
                break;
        }
    }
}

void AppSettings::openDateTimeEditorPage()
{
    _open_date_time_editor_requested = false;
    pushPage(std::make_unique<settings::DateTimeEditorPage>());
}

void AppSettings::openAboutPage()
{
    _open_about_requested = false;
    pushPage(std::make_unique<settings::AboutPage>());
}

void AppSettings::openRgbTestPage()
{
    _open_rgb_test_requested = false;
    pushPage(std::make_unique<settings::RgbTestPage>());
}
