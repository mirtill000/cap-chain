/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_update.h"

#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <mooncake_log.h>
#include <utility>

namespace {

constexpr std::uint32_t ConnectTimeoutMs = 30000;
constexpr std::uint32_t RestartDelayMs   = 1500;
constexpr int MinimumBatteryLevel        = 30;

const char* errorText(OtaError error)
{
    switch (error) {
        case OtaError::NoKey:
            return "Updates are off";
        case OtaError::NotFound:
            return "No release yet";
        case OtaError::Signature:
            return "Invalid signature";
        case OtaError::Flash:
            return "Update failed";
        default:
            return "No connection";
    }
}

}  // namespace

AppUpdate::AppUpdate()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Update";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_update);
    app_info.userData = &_theme_color;
}

void AppUpdate::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppUpdate::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _message.clear();
    _previous_version = GetHAL().otaPreviousVersion();
    _selected         = 0;
    _asking_go_back   = false;
    _connecting       = false;
    _wifi_started     = false;
    _restarting       = false;
    GetHAL().cancelOta();
    _view = std::make_unique<update::UpdateView>();
    refresh();
}

void AppUpdate::onRunning()
{
    if (_view == nullptr) {
        return;
    }

    auto& hal               = GetHAL();
    const std::uint32_t now = hal.millis();
    const auto event        = _key_manager.update();

    if (!_restarting && hal.otaStatus().state == OtaState::Installed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _restarting = true;
        _restart_at = now + RestartDelayMs;
    }
    if (_restarting) {
        if (static_cast<std::int32_t>(now - _restart_at) >= 0) {
            hal.restart();
        }
    } else if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    } else if (event == input::KeyEvent::Previous || event == input::KeyEvent::Next) {
        const int target = _selected + (event == input::KeyEvent::Next ? 1 : -1);
        if (target >= 0 && target < static_cast<int>(_actions.size())) {
            _selected = target;
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        } else if (!_actions.empty()) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
    } else if (event == input::KeyEvent::OkPressed && _selected < static_cast<int>(_actions.size())) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        run(_actions[static_cast<std::size_t>(_selected)]);
    }

    updateConnection(now);
    refresh();
    _view->update(now);
}

void AppUpdate::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    GetHAL().cancelOta();
    if (_wifi_started) {
        GetHAL().stopWifiStation();
        _wifi_started = false;
    }
    _view.reset();
}

void AppUpdate::run(Action action)
{
    auto& hal = GetHAL();
    _selected = 0;
    _message.clear();
    switch (action) {
        case Action::Check:
            check();
            break;
        case Action::Install:
            if (hal.getPowerSource() == PowerSource::Battery && hal.getBatteryLevel() < MinimumBatteryLevel) {
                showMessage("Charge first");
            } else if (!hal.startOtaInstall()) {
                showMessage("Update failed");
            }
            break;
        case Action::AskGoBack:
            _asking_go_back = true;
            _selected       = 1;
            break;
        case Action::GoBack:
            _asking_go_back = false;
            if (hal.restorePreviousVersion()) {
                _restarting = true;
                _restart_at = hal.millis() + RestartDelayMs;
            } else {
                _previous_version.clear();
                showMessage("Not available");
            }
            break;
        case Action::Cancel:
            _asking_go_back = false;
            break;
    }
}

void AppUpdate::check()
{
    auto& hal = GetHAL();
    if (hal.isWifiConnected()) {
        if (!hal.startOtaCheck() && hal.otaStatus().state != OtaState::Failed) {
            showMessage("Try again soon");
        }
        return;
    }
    if (!hal.startWifiStation()) {
        showMessage("Set up Wi-Fi first");
        return;
    }
    _wifi_started    = true;
    _connecting      = true;
    _connect_started = hal.millis();
}

void AppUpdate::updateConnection(std::uint32_t now)
{
    if (!_connecting) {
        return;
    }
    if (GetHAL().isWifiConnected()) {
        _connecting = false;
        check();
    } else if (GetHAL().getWifiState() == WifiState::Failed || now - _connect_started >= ConnectTimeoutMs) {
        _connecting = false;
        showMessage("No connection");
    }
}

void AppUpdate::showMessage(std::string message)
{
    audio::play_ui_sfx(audio::UiSfx::Boundary);
    _message = std::move(message);
}

void AppUpdate::refresh()
{
    const OtaStatus status = GetHAL().otaStatus();
    if (status.state == OtaState::Checking || status.state == OtaState::Installing) {
        screen_off::stayOn();
        alarms::service().hold();
    }
    update::Content content;
    content.caption = "Installed";
    content.title   = GetHAL().otaCurrentVersion();
    _actions        = {Action::Check};

    if (_restarting) {
        content.caption = "Done";
        content.title   = "Restarting";
        _actions.clear();
    } else if (_asking_go_back) {
        content.caption = "Go back to";
        content.title   = _previous_version;
        _actions        = {Action::GoBack, Action::Cancel};
    } else if (_connecting) {
        content.caption = "Connecting...";
        _actions.clear();
    } else if (!_message.empty()) {
        content.caption = _message;
        if (status.state == OtaState::Available) {
            content.title = status.version;
            _actions      = {Action::Install};
        }
    } else {
        switch (status.state) {
            case OtaState::Checking:
                content.caption = "Checking...";
                _actions.clear();
                break;
            case OtaState::UpToDate:
                content.caption = "Up to date";
                break;
            case OtaState::Available:
                content.caption = "New version";
                content.title   = status.version;
                _actions        = {Action::Install};
                break;
            case OtaState::Installing:
                content.caption  = "Installing " + status.version;
                content.title    = std::to_string(status.progress) + "%";
                content.progress = status.progress;
                _actions.clear();
                break;
            case OtaState::Failed:
                content.caption = errorText(status.error);
                break;
            default:
                break;
        }
    }

    if (!_actions.empty() && !_asking_go_back && !_previous_version.empty()) {
        _actions.push_back(Action::AskGoBack);
    }
    for (const auto action : _actions) {
        switch (action) {
            case Action::Check:
                content.buttons.emplace_back("Check");
                break;
            case Action::Install:
                content.buttons.emplace_back("Install");
                break;
            case Action::AskGoBack:
                content.buttons.emplace_back("Go back");
                break;
            case Action::GoBack:
                content.buttons.emplace_back("Yes");
                break;
            case Action::Cancel:
                content.buttons.emplace_back("No");
                break;
        }
    }
    _selected        = std::clamp(_selected, 0, std::max(0, static_cast<int>(_actions.size()) - 1));
    content.selected = _selected;
    _view->setContent(std::move(content));
}
