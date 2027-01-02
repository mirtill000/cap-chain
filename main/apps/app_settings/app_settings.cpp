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
#include <apps/app_alarms/alarm_service.h>
#include <apps/app_pet/pet_steps.h>
#include <apps/app_launcher/favorites.h>
#include <apps/app_launcher/folders.h>
#include <apps/app_launcher/next_app.h>
#include <apps/app_launcher/held_apps.h>
#include <apps/app_remotes/remote_book.h>
#include <array>
#include <cstdio>
#include <apps/common/audio/audio.h>
#include <apps/common/motion/motion_sensor.h>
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

// The clock and the battery change while the menu is open.
constexpr std::uint32_t ValuesMs = 2000;

// In the order of motion::Sensitivity.
constexpr std::array<std::string_view, 3> SensitivityNames = {"Low", "Normal", "High"};

using settings::view::ActionItem;
using settings::view::MenuSection;
using settings::view::RollerItem;
using settings::view::SegmentedItem;
using settings::view::SliderItem;
using settings::view::SwitchItem;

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

int screenOffIndex(int seconds)
{
    int found = 0;
    for (std::size_t index = 0; index < ScreenOffTimes.size(); ++index) {
        if (ScreenOffTimes[index].seconds <= seconds) {
            found = static_cast<int>(index);
        }
    }
    return found;
}

std::string counted(std::size_t count, const std::string& thing)
{
    return std::to_string(count) + " " + thing + (count == 1 ? "" : "s");
}

std::string clockText()
{
    constexpr std::array<const char*, 12> Months = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    DateTime now;
    if (!GetHAL().getDateTime(now) || now.month < 1 || now.month > 12) {
        return "Not set";
    }
    return alarms::timeText(now.hour, now.minute) + ", " + std::to_string(now.day) + " " +
           Months[static_cast<std::size_t>(now.month - 1)];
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
    if (const int index = std::exchange(_root_index, 0); index > 0) {
        _menu_view->moveTo(index);
        const auto& frame = _menu_view->getSelectedKeyframe();
        _menu_view->getSelectorPostion().teleport(frame.x, frame.y);
        _menu_view->getSelectorShape().teleport(frame.width, frame.height);
    }
    _open_device_page_requested = std::exchange(_resume_page, DevicePage::None);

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

    if (current_time - _values_at >= ValuesMs && !_page_transition.active()) {
        refreshValues(_page_stack.size());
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
        if (_clock_sync.update(current_time)) {
            refreshValues(_page_stack.size());
        }
        if (_clock_sync.running()) {
            screen_off::stayOn();
        }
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
            return;
        }
        handleRequests();
        return;
    }

    if (_menu_view != nullptr) {
        if (!_menu_view->handleInput(event) && event == input::KeyEvent::Home) {
            close();
            return;
        }
        _menu_view->update(current_time);
    } else if (event == input::KeyEvent::Home) {
        close();
        return;
    }

    handleRequests();
}

void AppSettings::handleRequests()
{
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
        _root_index = _menu_view->getSelectedOptionIndex();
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
    _clock_sync.stop();
    _values.clear();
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
    using settings::view::ActionItem;

    Sections sections;
    _values.clear();
    auto& device = sections.emplace_back("Device");
    addPage(device, "Wi-Fi", DevicePage::Wifi, []() { return counted(GetHAL().savedWifiNames().size(), "network"); });
    addPage(device, "Display", DevicePage::Display,
            []() { return "Light " + std::to_string(GetHAL().deviceSettings().backlightBrightness) + "%"; });
    addPage(device, "Sound", DevicePage::Sound, []() {
        const int volume = GetHAL().deviceSettings().speakerVolume;
        return volume > 0 ? "Volume " + std::to_string(volume) + "%" : std::string("Off");
    });
    addPage(device, "Date & Time", DevicePage::DateTime, clockText);
    addPage(device, "Battery", DevicePage::Battery, []() { return std::to_string(GetHAL().getBatteryLevel()) + "%"; });

    auto& personal = sections.emplace_back("Personal");
    addPage(personal, "Home & Buttons", DevicePage::Home, []() { return std::string("Tiles, favorites, keys"); });
    addPage(personal, "Standby", DevicePage::Standby, []() {
        const auto& settings = GetHAL().deviceSettings();
        return std::string(screensaver::find(settings.screensaver).label) + ", " +
               std::string(ScreenOffTimes[static_cast<std::size_t>(screenOffIndex(settings.screenOffSeconds))].label);
    });
    addPage(personal, "Motion", DevicePage::Motion,
            []() { return std::string(SensitivityNames[static_cast<std::size_t>(motion::loadSensitivity())]); });

    auto& system = sections.emplace_back("System");
    auto& update = system.addItem<ActionItem>("Update", [this]() { openApp("Update", DevicePage::None); });
    update.setValue("Now " + GetHAL().otaCurrentVersion());
    addPage(system, "Device check", DevicePage::System, []() { return std::string("Check-up, tests"); });

    _menu_view = std::make_unique<settings::view::MenuView>();
    _menu_view->init(std::move(sections));
}

/* --------------------------------- Values --------------------------------- */

void AppSettings::addPage(settings::view::MenuSection& section, std::string_view label, DevicePage page, Value value)
{
    auto& item = section.addItem<settings::view::ActionItem>(label, [this, page]() { requestDevicePage(page); });
    // The menu does not exist yet: a page that is being built is not in the stack.
    keepValue(item, _menu_view == nullptr ? 0 : _page_stack.size() + 1, std::move(value));
}

void AppSettings::keepValue(settings::view::ActionItem& item, std::size_t depth, Value value)
{
    item.setValue(value());
    _values.push_back({depth, &item, std::move(value)});
}

void AppSettings::refreshValues(std::size_t depth)
{
    _values_at = GetHAL().millis();
    for (const auto& value : _values) {
        if (value.depth == depth) {
            value.item->setValue(value.value());
        }
    }
}

void AppSettings::openApp(const char* name, DevicePage from)
{
    _open_app_requested = name;
    _resume_page        = from;
}

bool AppSettings::saved(bool success, const char* what)
{
    if (!success) {
        mclog::tagError(getAppInfo().name, "failed to save {}", what);
        ::view::pop_a_toast("Not saved", ::view::ToastType::Error);
    }
    return success;
}

bool AppSettings::change(const std::function<void(DeviceSettings&)>& edit)
{
    DeviceSettings next = GetHAL().deviceSettings();
    edit(next);
    return saved(GetHAL().saveDeviceSettings(next), "the settings");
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
    if (_page_stack.size() == 1) {
        // Not the editor that is opened from the page of the button.
        _clock_sync.stop();
    }
    if (!_page_stack.empty()) {
        // What the page changed.
        refreshValues(_page_stack.size() - 1);
    }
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
        const std::size_t closed = _page_stack.size();
        _values.erase(std::remove_if(_values.begin(), _values.end(),
                                     [closed](const LiveValue& value) { return value.depth >= closed; }),
                      _values.end());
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
    _open_device_page_requested = DevicePage::None;
    Sections sections;
    switch (page) {
        case DevicePage::Wifi:
            buildWifi(sections);
            break;
        case DevicePage::Display:
            buildDisplay(sections);
            break;
        case DevicePage::Sound:
            buildSound(sections);
            break;
        case DevicePage::DateTime:
            buildDateTime(sections);
            break;
        case DevicePage::Battery:
            buildBattery(sections);
            break;
        case DevicePage::Home:
            buildHome(sections);
            break;
        case DevicePage::Dashboard:
            buildDashboard(sections);
            break;
        case DevicePage::Favorites:
            buildFavorites(sections);
            break;
        case DevicePage::Shortcuts:
            buildShortcuts(sections);
            break;
        case DevicePage::Standby:
            buildStandby(sections);
            break;
        case DevicePage::Motion:
            buildMotion(sections);
            break;
        case DevicePage::System:
            buildSystem(sections);
            break;
        case DevicePage::Checkup:
            buildCheckup(sections);
            break;
        case DevicePage::None:
            return;
    }
    pushPage(std::make_unique<settings::MenuPage>(std::move(sections)));
}

/* ---------------------------------- Pages --------------------------------- */

void AppSettings::buildWifi(Sections& sections)
{
    auto& wifi  = sections.emplace_back("Wi-Fi");
    auto& saved = wifi.addItem<ActionItem>("Saved networks", [this]() { requestNetworkPage(NetworkPage::Saved); });
    keepValue(saved, _page_stack.size() + 1, []() {
        const auto names = GetHAL().savedWifiNames();
        return names.empty() ? std::string("None yet")
                             : (names.size() == 1 ? names.front() : counted(names.size(), "network"));
    });
    auto& add = wifi.addItem<ActionItem>("Add network", [this]() { requestNetworkPage(NetworkPage::Add); });
    add.setValue("With the buttons");
    auto& phone = wifi.addItem<ActionItem>("Set up by phone", [this]() { requestNetworkPage(NetworkPage::Wifi); });
    phone.setValue("Easier to type");
}

void AppSettings::buildDisplay(Sections& sections)
{
    const auto& now = GetHAL().deviceSettings();
    auto& display   = sections.emplace_back("Display");
    display.addItem<SliderItem>(
        "Brightness", now.backlightBrightness, 10, 100, 5,
        [](int brightness) { GetHAL().setBackLightBrightness(brightness); },
        [this](int brightness) {
            const int before = GetHAL().deviceSettings().backlightBrightness;
            if (!change([brightness](DeviceSettings& next) { next.backlightBrightness = brightness; })) {
                GetHAL().setBackLightBrightness(before);
                return false;
            }
            return true;
        },
        [](int brightness) { GetHAL().setBackLightBrightness(brightness); });
    display.addItem<RollerItem>(
        "Night Mode", std::vector<std::string_view>(std::begin(night::Names), std::end(night::Names)),
        static_cast<int>(night::mode()), false, RollerItem::ChangedCallback{},
        [this](int index) { return saved(night::setMode(static_cast<night::Mode>(index)), "the night mode"); });
    display.addItem<SegmentedItem>(
        "Rotation", std::vector<std::string_view>{"0", "90", "180", "270"}, now.displayRotation, false,
        SegmentedItem::ChangedCallback{}, [this](int rotation) {
            const int before = GetHAL().deviceSettings().displayRotation;
            if (!GetHAL().setDisplayRotation(rotation)) {
                mclog::tagError(getAppInfo().name, "failed to apply display rotation: {}", rotation);
                return false;
            }
            if (!change([rotation](DeviceSettings& next) { next.displayRotation = rotation; })) {
                GetHAL().setDisplayRotation(before);
                return false;
            }
            return true;
        });
}

void AppSettings::buildSound(Sections& sections)
{
    const auto& now = GetHAL().deviceSettings();
    auto& sound     = sections.emplace_back("Sound");
    sound.addItem<SliderItem>(
        "Volume", now.speakerVolume, 0, 100, 5, [](int volume) { GetHAL().setSpeakerVolume(volume); },
        [this](int volume) {
            const int before = GetHAL().deviceSettings().speakerVolume;
            if (!change([volume](DeviceSettings& next) { next.speakerVolume = volume; })) {
                GetHAL().setSpeakerVolume(before);
                return false;
            }
            // To hear how loud it is, also without the key sounds.
            audio::play_note(76, 0.15F, 0.5F);
            return true;
        },
        [](int volume) { GetHAL().setSpeakerVolume(volume); });
    sound.addItem<SwitchItem>("Key Sounds", now.buttonSfxEnabled, [this](bool enabled) {
        if (!change([enabled](DeviceSettings& next) { next.buttonSfxEnabled = enabled; })) {
            return false;
        }
        if (enabled) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
        }
        return true;
    });
}

void AppSettings::buildDateTime(Sections& sections)
{
    const auto& now         = GetHAL().deviceSettings();
    const std::size_t depth = _page_stack.size() + 1;
    auto& date_time         = sections.emplace_back("Date & Time");
    auto& sync = date_time.addItem<ActionItem>("Sync Now", [this]() { _clock_sync.start(GetHAL().millis()); });
    keepValue(sync, depth, [this]() { return _clock_sync.text(); });
    date_time.addItem<SwitchItem>("Automatic Sync", now.autoTimeSync, [this](bool enabled) {
        if (!change([enabled](DeviceSettings& next) { next.autoTimeSync = enabled; })) {
            return false;
        }
        if (enabled && !settings::hasTimeZone()) {
            ::view::pop_a_toast("Choose the time zone", ::view::ToastType::Warning);
        }
        return true;
    });
    date_time.addItem<RollerItem>("Time Zone", timeZoneLabels(), timeZoneIndex(now.timezone), true,
                                  RollerItem::ChangedCallback{}, [this](int index) {
                                      const auto& option       = timeZoneOption(index);
                                      const std::string before = GetHAL().deviceSettings().timezone;
                                      if (!GetHAL().setTimezone(option.value)) {
                                          mclog::tagError(getAppInfo().name, "failed to apply timezone: {}",
                                                          option.value);
                                          return false;
                                      }
                                      if (!change([&option](DeviceSettings& next) { next.timezone = option.value; })) {
                                          GetHAL().setTimezone(before);
                                          return false;
                                      }
                                      refreshValues(_page_stack.size());
                                      return true;
                                  });
    auto& by_hand = date_time.addItem<ActionItem>("Set by hand", [this]() { _open_date_time_editor_requested = true; });
    keepValue(by_hand, depth, clockText);
    date_time.addItem<SwitchItem>("24-Hour Clock", now.use24HourClock, [this](bool enabled) {
        const bool done = change([enabled](DeviceSettings& next) { next.use24HourClock = enabled; });
        refreshValues(_page_stack.size());
        return done;
    });
}

void AppSettings::buildBattery(Sections& sections)
{
    auto& battery = sections.emplace_back("Battery");
    battery.addItem<SwitchItem>("Power Save", power_save::enabled(), [this](bool enabled) {
        return saved(power_save::setEnabled(enabled), "the power saving");
    });
    std::vector<std::string_view> labels;
    for (const auto& time : power_save::PowerOffTimes) {
        labels.push_back(time.label);
    }
    battery.addItem<RollerItem>(
        "Turn off after", std::move(labels), power_save::powerOffTime(), false, RollerItem::ChangedCallback{},
        [this](int index) { return saved(power_save::setPowerOffTime(index), "the power off"); });
    battery.addItem<SwitchItem>("Count Steps", pet::stepsEnabled(),
                                [this](bool enabled) { return saved(pet::setStepsEnabled(enabled), "the steps"); });
    auto& state = sections.emplace_back("State");
    keepValue(state.addItem<ActionItem>("Charge"), _page_stack.size() + 1, []() {
        char text[24] = {};
        std::snprintf(text, sizeof(text), "%d%%, %.2f V%s", GetHAL().getBatteryLevel(),
                      GetHAL().getBatteryVoltage() / 1000.0, GetHAL().isBatteryCharging() ? ", charging" : "");
        return std::string(text);
    });
    const std::string standby = power_save::lastStandby();
    state.addItem<ActionItem>("Last standby").setValue(standby.empty() ? "Nothing yet" : standby);
}

void AppSettings::buildHome(Sections& sections)
{
    auto& home = sections.emplace_back("Home & Buttons");
    addPage(home, "Dashboard", DevicePage::Dashboard,
            []() { return counted(launcher::loadShortcuts().size(), "tile"); });
    addPage(home, "Favorites", DevicePage::Favorites,
            []() { return counted(launcher::loadFavorites().size(), "app"); });
    addPage(home, "Shortcuts", DevicePage::Shortcuts, []() { return std::string("Buttons held down"); });
}

void AppSettings::buildDashboard(Sections& sections)
{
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
}

void AppSettings::buildFavorites(Sections& sections)
{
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
                return saved(launcher::setFavorite(name, favorite), "the favorites");
            });
        }
    }
}

void AppSettings::buildShortcuts(Sections& sections)
{
    constexpr std::array<std::string_view, launcher::HeldKeyCount> Labels = {"Hold PREV", "Hold OK", "Hold NEXT"};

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
            Labels[key], std::move(labels), selected, true, RollerItem::ChangedCallback{}, [this, key](int index) {
                auto apps       = launcher::loadHeldApps();
                apps.names[key] = index > 0 ? _app_names[static_cast<std::size_t>(index - 1)] : std::string{};
                return saved(launcher::saveHeldApps(apps), "the shortcuts");
            });
    }
    shortcuts.addItem<SwitchItem>("Also in standby", held.asleep, [this](bool enabled) {
        auto apps   = launcher::loadHeldApps();
        apps.asleep = enabled;
        return saved(launcher::saveHeldApps(apps), "the shortcuts");
    });
}

void AppSettings::buildStandby(Sections& sections)
{
    const auto& now = GetHAL().deviceSettings();
    auto& saver     = sections.emplace_back("Screensaver");
    std::vector<std::string_view> labels;
    int selected       = 0;
    const auto& savers = screensaver::registry();
    for (std::size_t index = 0; index < savers.size(); ++index) {
        labels.push_back(savers[index].label);
        if (savers[index].id == now.screensaver) {
            selected = static_cast<int>(index);
        }
    }
    saver.addItem<RollerItem>("Screensaver", std::move(labels), selected, false, RollerItem::ChangedCallback{},
                              [this](int index) {
                                  return change([index](DeviceSettings& next) {
                                      next.screensaver = screensaver::registry()[static_cast<std::size_t>(index)].id;
                                  });
                              });
    saver.addItem<ActionItem>("Preview", [this]() { _preview_screensaver_requested = true; });

    auto& standby = sections.emplace_back("Display off");
    std::vector<std::string_view> times;
    for (const auto& time : ScreenOffTimes) {
        times.push_back(time.label);
    }
    standby.addItem<RollerItem>("Screen Off", std::move(times), screenOffIndex(now.screenOffSeconds), false,
                                RollerItem::ChangedCallback{}, [this](int index) {
                                    return change([index](DeviceSettings& next) {
                                        next.screenOffSeconds = ScreenOffTimes[static_cast<std::size_t>(index)].seconds;
                                    });
                                });
    // The first press does nothing with the display off or under the screensaver.
    standby.addItem<SwitchItem>("Pocket Lock", screen_off::isPocketLocked(), [this](bool enabled) {
        return saved(screen_off::setPocketLocked(enabled), "the pocket lock");
    });
}

void AppSettings::buildMotion(Sections& sections)
{
    auto& motion = sections.emplace_back("Games with motion");
    motion.addItem<SegmentedItem>(
        "Sensitivity", std::vector<std::string_view>(SensitivityNames.begin(), SensitivityNames.end()),
        static_cast<int>(motion::loadSensitivity()), false, SegmentedItem::ChangedCallback{}, [this](int index) {
            return saved(motion::saveSensitivity(static_cast<motion::Sensitivity>(index)), "the sensitivity");
        });
    motion.addItem<SwitchItem>("Inverted flight", motion::loadInvertedPitch(), [this](bool inverted) {
        return saved(motion::saveInvertedPitch(inverted), "the pitch");
    });
    motion.addItem<ActionItem>("Motion Test", [this]() { openApp("Motion Test", DevicePage::Motion); })
        .setValue("Try and calibrate");
}

void AppSettings::buildSystem(Sections& sections)
{
    auto& system = sections.emplace_back("Device check");
    addPage(system, "Check-up", DevicePage::Checkup, []() { return std::string("Memory, fps, crashes"); });
    system.addItem<ActionItem>("LED Test", [this]() { _open_rgb_test_requested = true; }).setValue("Colors");
    system.addItem<ActionItem>("I2C Scan", [this]() { openApp("I2C Scan", DevicePage::System); })
        .setValue("Grove port");
    // The original page begins with the joke of a crash: it stays hidden behind five presses in a row.
    system
        .addItem<ActionItem>("Version",
                             [this]() {
                                 const std::uint32_t now = GetHAL().millis();
                                 _version_clicks         = now - _version_clicked_at > 900 ? 1 : _version_clicks + 1;
                                 _version_clicked_at     = now;
                                 if (_version_clicks == 5) {
                                     _version_clicks       = 0;
                                     _open_about_requested = true;
                                 }
                             })
        .setValue("Capitano " + GetHAL().otaCurrentVersion());
}

void AppSettings::buildCheckup(Sections& sections)
{
    _checkup = settings::checkup();
    for (const auto& part : _checkup) {
        auto& section = sections.emplace_back(part.title);
        for (const auto& line : part.lines) {
            auto& item = section.addItem<ActionItem>(line.text);
            if (!line.value.empty()) {
                item.setValue(line.value);
            }
        }
    }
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
    return this->saved(launcher::saveShortcuts(saved), "the tiles");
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
