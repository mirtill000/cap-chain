/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_launcher.h"

#include "favorites.h"
#include "next_app.h"

#ifdef ESP_PLATFORM
#include <cmath>
#include <apps/common/splash/splash.h>
#endif
#include <apps/app_alarms/alarm_service.h>
#include <apps/common/audio/audio.h>
#include <apps/common/night/night.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/toast/toast.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <algorithm>

namespace {

// Of the selector: it covers the screen between the dashboard and the carousel.
std::uint32_t menuColor()
{
    return night::palette().selector;
}

constexpr std::uint32_t InputIntervalMs = 20;
// Then the display turns off as in the apps.
constexpr std::uint32_t ScreensaverMs        = 5 * 60 * 1000;
constexpr std::uint32_t BatteryScreensaverMs = 60 * 1000;

std::uint32_t screensaverTime()
{
    return power_save::active() ? BatteryScreensaverMs : ScreensaverMs;
}

}  // namespace

bool AppLauncher::openApp(int app)
{
    if (!AppLauncherBase::openApp(app)) {
        return false;
    }
    GetHAL().noteOpenApp(mooncake::GetMooncake().getAppInfo(app).name);
    return true;
}

void AppLauncher::onLauncherCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
    open();
}

void AppLauncher::onLauncherOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    launcher::setAppOpen(false);
    GetHAL().noteOpenApp("the menu");
    const bool in_the_dark = std::exchange(_left_in_the_dark, false);
    GetHAL().setDisplayRenderer(DisplayRenderer::Gfx);
    // An app that has just closed may ask for another one.
    if (const auto next = launcher::takeNextApp(); next && openApp(_find_app(*next))) {
        return;
    }
    _screensaver.reset(GetHAL().millis());
    _key_manager     = {};
    _last_input_poll = GetHAL().millis();
    _used_at         = _last_input_poll - (in_the_dark ? ScreensaverMs : 0U);
    _held_key.reset();
    _held_apps = launcher::loadHeldApps();
    for (auto& app : _held_apps.names) {
        // Without the apps that are gone.
        app = _find_app(app) < 0 ? std::string{} : app;
    }

#ifdef ESP_PLATFORM
    if (_boot_splash_pending) {
        // First launch after boot: keep the HAL splash on screen while the
        // backlight fades up, then hold it briefly before revealing the launcher.
        _boot_splash_pending = false;
        _boot_fade_target    = night::light(GetHAL().getBackLightBrightness());
        _boot_fade_start     = GetHAL().millis();
        _boot_fading         = true;
    } else {
        _create_screen();
    }
#else
    _create_screen();
#endif
}

std::vector<mooncake::AppProps_t> AppLauncher::_items()
{
    auto items = getAppProps();
    if (_folder == launcher::Folder::Favorites) {
        // In the order in which they were chosen.
        std::vector<mooncake::AppProps_t> favorites;
        for (const auto& name : launcher::loadFavorites()) {
            for (const auto& item : items) {
                if (item.info.name == name) {
                    favorites.push_back(item);
                }
            }
        }
        return favorites;
    }
    items.erase(std::remove_if(items.begin(), items.end(),
                               [this](const auto& item) { return launcher::folderOf(item.appID) != _folder; }),
                items.end());
    const auto folders = launcher::folderItems(_folder);
    // Inside a folder they come first: they hold most of the apps.
    items.insert(_folder ? items.begin() : items.end(), folders.begin(), folders.end());
    if (!_folder) {
        // Settings is the last one.
        std::stable_partition(items.begin(), items.end(),
                              [](const auto& item) { return item.info.name != "Settings"; });
    }
    return items;
}

// Position in the carousel that is shown.
int& AppLauncher::_index()
{
    return _folder ? _folder_indexes[static_cast<std::size_t>(*_folder)] : _root_index;
}

void AppLauncher::_create_view(std::optional<std::uint32_t> transitionColor)
{
    _view.reset();
    view::getToastManager().clear();
    if (_folder && _items().empty()) {
        // The last favorite was removed.
        _folder.reset();
    }
    _view = std::make_unique<view::LauncherView>();
    _view->init(_items(), _index(), transitionColor);
    _view->onAppClicked = [this](int appId) { _handle_click(appId); };
    _view->onAppHeld    = [this](int appId) { _toggle_favorite(appId); };
    _view->onHome       = [this]() { (_folder ? _folder_to_leave : _dashboard_to_open) = true; };
}

void AppLauncher::_create_screen()
{
    alarms::service().start();
    if (!_on_dashboard) {
        _create_view();
        return;
    }
    std::optional<std::uint32_t> color = std::exchange(_held_color, std::nullopt);
    if (_dashboard_item && *_dashboard_item != view::DashboardView::Menu) {
        color = _app_color(_dashboard_app(*_dashboard_item));
    }
    _create_dashboard(_dashboard_item.value_or(view::DashboardView::Menu), color);
}

void AppLauncher::_create_dashboard(view::DashboardView::Item selected, std::optional<std::uint32_t> transitionColor)
{
    _view.reset();
    view::getToastManager().clear();
    _on_dashboard = true;
    _dashboard    = std::make_unique<view::DashboardView>();
    _dashboard->init(selected, transitionColor, _shortcut_tiles(), _forecast_update);
    _dashboard->setOkOnRelease(!launcher::heldApp(_held_apps, launcher::Key::Ok).empty());
    _dashboard->onOpen = [this](view::DashboardView::Item item) { _dashboard_item = item; };
}

// -1 when it is not installed.
int AppLauncher::_dashboard_app(view::DashboardView::Item item)
{
    using Kind = launcher::Shortcut::Kind;
    if (item < 0 || item >= static_cast<int>(_shortcuts.size())) {
        return -1;
    }
    const auto& shortcut = _shortcuts[static_cast<std::size_t>(item)];
    switch (shortcut.kind) {
        case Kind::App:
            return _find_app(shortcut.name);
        case Kind::Weather:
            return _find_app("Weather");
        case Kind::Alarm:
            return _find_app("Alarm & Timer");
        case Kind::Pet:
            return _find_app("Pet");
        default:
            return -1;
    }
}

std::vector<view::ShortcutTile> AppLauncher::_shortcut_tiles()
{
    _shortcuts = launcher::loadShortcuts();
    // Without the apps that are gone.
    _shortcuts.erase(std::remove_if(_shortcuts.begin(), _shortcuts.end(),
                                    [this](const auto& shortcut) {
                                        return shortcut.kind == launcher::Shortcut::Kind::App &&
                                               _find_app(shortcut.name) < 0;
                                    }),
                     _shortcuts.end());
    std::vector<view::ShortcutTile> tiles;
    for (const auto& shortcut : _shortcuts) {
        view::ShortcutTile tile;
        tile.shortcut = shortcut;
        const int app = _dashboard_app(static_cast<int>(tiles.size()));
        tile.color    = _app_color(app);
        for (const auto& item : getAppProps()) {
            if (item.appID == app) {
                tile.icon = static_cast<const gfx_image_dsc_t*>(item.info.icon);
            }
        }
        tiles.push_back(std::move(tile));
    }
    return tiles;
}

int AppLauncher::_find_app(const std::string& name)
{
    for (const auto& app : getAppProps()) {
        if (app.info.name == name) {
            return app.appID;
        }
    }
    return -1;
}

std::uint32_t AppLauncher::_app_color(int appId)
{
    for (const auto& app : getAppProps()) {
        if (app.appID == appId && app.info.userData != nullptr) {
            return *static_cast<const std::uint32_t*>(app.info.userData);
        }
    }
    return menuColor();
}

bool AppLauncher::_read_hold(std::uint32_t now, bool fromSleep)
{
    using launcher::Key;
    auto& hal           = GetHAL();
    const bool previous = hal.btnB.isDown();
    const bool ok       = hal.btnA.isDown();
    const bool next     = hal.btnC.isDown();
    const bool one      = !hal.btnPwr.isDown() && (previous ? 1 : 0) + (ok ? 1 : 0) + (next ? 1 : 0) == 1;
    const Key down      = !one ? Key::None : (previous ? Key::Previous : (ok ? Key::Ok : Key::Next));
    const bool was_free = _held_key.key() == Key::None;
    const bool arrived  = _held_key.update(down, hal.anyButtonDown(), now);
    if (was_free) {
        // The display wakes before the button is seen here.
        _hold_from_sleep = fromSleep || _was_asleep;
    }
    _was_asleep = fromSleep;
    return arrived;
}

void AppLauncher::_open_held(const std::string& app)
{
    mclog::tagInfo(getAppInfo().name, "held for {}", app);
    // Letting it go must not do anything else.
    screen_off::waitForRelease();
    launcher::setOpenedByHold(app);
}

void AppLauncher::_update_hold(std::uint32_t now)
{
    const bool arrived = _read_hold(now, _screensaver.active() || screen_off::isAsleep());
    const auto& app    = launcher::heldApp(_held_apps, _held_key.key());
    // The menu keeps its buttons for itself while it is awake.
    const bool usable = _hold_from_sleep ? _held_apps.asleep : _dashboard != nullptr;
    if (_dashboard && _dashboard->canOpen()) {
        const bool shown = usable && !app.empty() && _held_key.progress() > 0.0F;
        _dashboard->showHold(shown ? app : std::string{}, shown ? _held_key.progress() : 0.0F);
    }
    if (!arrived || app.empty() || !usable || (_dashboard && !_dashboard->canOpen())) {
        return;
    }
    _open_held(app);
    _held_app = _find_app(app);
    if (_dashboard) {
        _dashboard->openHeld(_app_color(_held_app));
        return;
    }
    _index() = _view->getSelectedOptionIndex();
    openApp(_held_app);
}

// Another app is open. Its buttons are its own, but not the one that wakes the display.
void AppLauncher::onLauncherSleeping()
{
    if (!isAppRunning()) {
        return;
    }
    launcher::setAppOpen(true);
    if (launcher::takeLeaveInTheDark() && screen_off::isOff() && !GetHAL().anyButtonDown()) {
        _left_in_the_dark = true;
        mooncake::GetMooncake().closeApp(getRunningAppId());
        return;
    }
    const bool arrived = _read_hold(GetHAL().millis(), screen_off::isAsleep() && !screen_off::isWakingPressUsed());
    const auto& app    = launcher::heldApp(_held_apps, _held_key.key());
    if (!arrived || app.empty() || !_hold_from_sleep || !_held_apps.asleep) {
        return;
    }
    _open_held(app);
    // It ends as with the red button, and then the launcher opens the next one.
    launcher::openNext(app, {});
    mooncake::GetMooncake().closeApp(getRunningAppId());
}

void AppLauncher::_update_dashboard(std::uint32_t now, input::KeyEvent event)
{
    _dashboard_item.reset();
    _dashboard->handleInput(event);
    _dashboard->update(now);
    if (!_dashboard_item) {
        return;
    }
    if (*_dashboard_item == view::DashboardView::Menu) {
        _dashboard.reset();
        _on_dashboard = false;
        _root_index   = std::max(_root_index, 0);
        _create_view(menuColor());
        return;
    }
    const bool held = *_dashboard_item == view::DashboardView::Held;
    const int app   = held ? _held_app : _dashboard_app(*_dashboard_item);
    if (held) {
        _dashboard_item = view::DashboardView::Menu;
        _held_color     = _app_color(app);
    }
    if (app >= 0) {
        mclog::tagInfo(getAppInfo().name, "open app id: {}", app);
        openApp(app);
    } else {
        _create_dashboard(view::DashboardView::Menu);
    }
}

void AppLauncher::_handle_click(int appId)
{
    _index()        = _view->getSelectedOptionIndex();
    _folder_to_open = launcher::folderFromItemId(appId);
    if (!_folder_to_open) {
        mclog::tagInfo(getAppInfo().name, "open app id: {}", appId);
        openApp(appId);
    }
}

// In Favorites a removed app stays until the folder is left, so that doing it again puts it back.
void AppLauncher::_toggle_favorite(int appId)
{
    for (const auto& item : getAppProps()) {
        if (item.appID != appId) {
            continue;
        }
        const auto names = launcher::loadFavorites();
        const bool added = std::find(names.begin(), names.end(), item.info.name) == names.end();
        if (!launcher::setFavorite(item.info.name, added)) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
            view::pop_a_toast("Not saved", view::ToastType::Error);
            return;
        }
        audio::play_ui_sfx(added ? audio::UiSfx::Confirm : audio::UiSfx::Back);
        view::pop_a_toast(added ? "Added to Favorites" : "Not a favorite now",
                          added ? view::ToastType::Success : view::ToastType::Info);
        return;
    }
}

void AppLauncher::_update_folder()
{
    if (_folder_to_open) {
        const auto folder = *_folder_to_open;
        _folder_to_open.reset();
        _folder           = folder;
        const bool filled = !_items().empty();
        if (!filled) {
            _folder.reset();
        }
        _create_view(launcher::folderColor(folder));
        if (!filled) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
            view::pop_a_toast(folder == launcher::Folder::Favorites ? "Hold OK on an app" : "No apps yet");
        }
    } else if (_folder_to_leave) {
        const auto color = launcher::folderColor(*_folder);
        _index()         = _view->getSelectedOptionIndex();
        _folder          = launcher::parentOf(*_folder);
        _create_view(color);
    }
    _folder_to_leave = false;
}

void AppLauncher::onLauncherRunning()
{
    _clock_check.update(GetHAL().millis(), _forecast_update.state() == weather::ForecastUpdate::State::Running);
    // The screensaver comes first.
    if (GetHAL().millis() - _used_at < screensaverTime()) {
        screen_off::stayReadable();
    } else if (screen_off::isOff()) {
        // Nothing to draw, but the buttons must be read to wake it.
        _key_manager.update();
        if (!GetHAL().anyButtonDown()) {
            _read_hold(GetHAL().millis(), true);
            return;
        }
    }
#ifdef ESP_PLATFORM
    if (_boot_fading || _boot_holding) {
        const float seconds = static_cast<float>(GetHAL().millis() - _boot_fade_start) / 1000.0F;
        splash::draw(GetHAL().gfxCanvas(), seconds, GetHAL().otaCurrentVersion());
        GetHAL().presentGfx();
    }
    if (_boot_fading) {
        screen_off::keepLight();
        constexpr std::uint32_t BootFadeDurationMs = 500;
        const auto now                             = GetHAL().millis();
        const std::uint32_t elapsed                = now - _boot_fade_start;
        if (elapsed >= BootFadeDurationMs) {
            _boot_fading     = false;
            _boot_holding    = true;
            _boot_hold_start = now;
            GetHAL().setBackLightBrightness(_boot_fade_target);
        } else {
            const float t     = static_cast<float>(elapsed) / static_cast<float>(BootFadeDurationMs);
            const float eased = t * t * (3.0F - 2.0F * t);
            GetHAL().setBackLightBrightness(
                static_cast<int>(std::lround(eased * static_cast<float>(_boot_fade_target))));
        }
    } else if (_boot_holding) {
        constexpr std::uint32_t BootSplashHoldMs = 1000;
        if (GetHAL().millis() - _boot_hold_start >= BootSplashHoldMs) {
            _boot_holding = false;
            _create_screen();
            audio::play_ui_sfx(audio::UiSfx::Confirm);
        }
    }
#endif

    if (!_view && !_dashboard) {
        return;
    }
    auto& hal             = GetHAL();
    const auto now        = hal.millis();
    const bool poll_input = now - _last_input_poll > (_view ? _view->getConfig().readInputInterval : InputIntervalMs);
    input::KeyEvent event = input::KeyEvent::None;
    if (poll_input) {
        event            = _key_manager.update();
        _last_input_poll = now;
    }
    const bool activity =
        event != input::KeyEvent::None || hal.anyButtonDown() || hal.btnPwr.isPressed() || hal.btnA.isPressed() ||
        hal.btnB.isPressed() || hal.btnC.isPressed() ||
        (_view ? _view->isOpening() || _view->isPressing() : _dashboard->isOpening() || _dashboard->isWorking());
    if (activity) {
        _used_at = now;
    }
    if (_night != night::active()) {
        _night = night::active();
        _view ? _view->redraw() : _dashboard->redraw();
    }
    // Before the screensaver, which keeps the press that ends it for itself.
    if (poll_input) {
        _update_hold(now);
    }
    const bool was_active = _screensaver.active();
    const bool consumed   = _screensaver.update(now, activity);
    if (_screensaver.active()) {
        screen_off::underScreensaver();
    }
    if (was_active && !_screensaver.active()) {
        _view ? _view->redraw() : _dashboard->redraw();
    }
    if (consumed) {
        // The press that wakes the display can go on and open an app.
        if (_dashboard && !_screensaver.active()) {
            _update_dashboard(now, input::KeyEvent::None);
        } else if (_view && !_screensaver.active()) {
            _view->update(now);
        }
        return;
    }
    if (_dashboard) {
        _update_dashboard(now, event);
        return;
    }
    if (poll_input) {
        _view->handleInput(event);
    }
    _view->update(now);
    _update_folder();
    if (_dashboard_to_open) {
        _dashboard_to_open = false;
        _create_dashboard(view::DashboardView::Menu, menuColor());
    }
}

void AppLauncher::onLauncherClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _clock_check.stop();
    _screensaver.reset(GetHAL().millis());
    _view.reset();
    _dashboard.reset();
    view::getToastManager().clear();
}

void AppLauncher::onLauncherDestroy()
{
    mclog::tagInfo(getAppInfo().name, "on destroy");
}
