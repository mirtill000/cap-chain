/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_lan_ports.h"

#include "port_names.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/connection/network_consent.h>
#include <apps/common/lan_device/lan_device_text.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/text_view/plain_text.h>
#include <assets/assets.h>
#include <mooncake_log.h>
#include <string>
#include <utility>

using lan_ports::Theme;

namespace {

constexpr std::uint32_t RefreshMs = 300;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

constexpr std::uint16_t LastSmallPort = 1024;
constexpr std::uint16_t UpnpPort      = 1900;

std::string serviceOf(std::uint16_t number)
{
    const auto* port = lan_ports::findPort(number);
    return port == nullptr ? "" : port->service;
}

}  // namespace

AppLanPorts::AppLanPorts()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "LAN Ports";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_lan_ports);
    app_info.userData = &_theme_color;
}

void AppLanPorts::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppLanPorts::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _devices.clear();
    _page      = Page::Connecting;
    _shown     = 0;
    _searching = false;
    _dirty     = true;
    _connection.start();
}

void AppLanPorts::onRunning()
{
    using State             = common::Connection::State;
    const std::uint32_t now = GetHAL().millis();
    const State previous    = _connection.state();
    const State state       = _connection.update();
    if (state != previous) {
        _dirty = true;
        if (state == State::Connected) {
            connected();
        } else if (_page != Page::Connecting) {
            GetHAL().stopLanScan();
            stopCheck();
            _searching = false;
            _list.reset();
            _text.reset();
            _page = Page::Connecting;
        }
    }

    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_page != Page::Range && _page != Page::Ports && _page != Page::Details) {
            close();
            return;
        }
        goBack();
    } else if (event == input::KeyEvent::OkPressed) {
        if (_page == Page::Consent) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            // When it cannot be saved the question comes back next time.
            common::approveNetwork(GetHAL().getWifiStatus().ssid, common::NetworkUse::CheckPorts);
            search();
        } else if (_page == Page::Devices && !_devices.empty()) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            showRange();
        } else if (_page == Page::Range) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            check(_list->selected() == 1);
        } else if (_page == Page::Ports && _stage == Stage::Done) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            showDetails();
        } else if (_page == Page::Connecting && (state == State::Failed || state == State::NotSetUp)) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _connection.start();
            _dirty = true;
        }
    } else if (_list != nullptr) {
        _list->handleInput(event);
    } else if (_text != nullptr) {
        _text->handleInput(event);
    }

    if (_page == Page::Ports) {
        updateCheck();
    }
    if (_text != nullptr) {
        _text->update(now);
    } else if (_list != nullptr) {
        if (now - _refreshed_at >= RefreshMs) {
            refresh();
        }
        _list->update(now);
    } else if (_dirty) {
        _dirty = false;
        drawMessage();
        GetHAL().presentGfx();
    }
}

void AppLanPorts::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    // They use the connection.
    stopCheck();
    GetHAL().stopLanScan();
    _connection.stop();
    _list.reset();
    _text.reset();
    std::vector<LanDevice>().swap(_devices);
}

void AppLanPorts::connected()
{
    if (common::isNetworkApproved(GetHAL().getWifiStatus().ssid, common::NetworkUse::CheckPorts)) {
        search();
    } else {
        _page = Page::Consent;
    }
}

void AppLanPorts::search()
{
    _devices.clear();
    _shown     = 0;
    _searching = GetHAL().startLanScan();
    showDevices();
}

void AppLanPorts::showDevices()
{
    _page = Page::Devices;
    _list = std::make_unique<::view::ListView>(Theme);
    refresh();
    _list->select(_shown);
}

void AppLanPorts::showRange()
{
    // The devices found so far stay in the list.
    if (_page == Page::Devices) {
        _shown  = _list->selected();
        _device = _devices[_shown];
        GetHAL().stopLanScan();
        _searching = false;
    }
    _page = Page::Range;
    _list = std::make_unique<::view::ListView>(Theme);
    refresh();
}

void AppLanPorts::check(bool all)
{
    std::vector<std::uint16_t> ports;
    ports.reserve(lan_ports::Ports.size() + (all ? LastSmallPort : 0));
    // The most useful ones first.
    for (const auto& port : lan_ports::Ports) {
        ports.push_back(port.number);
    }
    for (std::uint16_t number = 1; all && number <= LastSmallPort; ++number) {
        if (lan_ports::findPort(number) == nullptr) {
            ports.push_back(number);
        }
    }
    if (!GetHAL().startPortCheck(_device.address, std::move(ports))) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    _ports.clear();
    _answers.clear();
    _identity  = {};
    _shown_row = 0;
    _stage     = Stage::Checking;
    showPorts();
}

void AppLanPorts::showPorts()
{
    _text.reset();
    _page = Page::Ports;
    _list = std::make_unique<::view::ListView>(Theme);
    refresh();
    _list->select(_shown_row);
}

void AppLanPorts::updateCheck()
{
    if (_stage == Stage::Checking || _stage == Stage::Identifying) {
        screen_off::stayOn();
    }
    if (_stage == Stage::Checking && GetHAL().portCheckProgress() >= 100) {
        _ports = GetHAL().openPorts();
        startIdentifying();
        refresh();
    } else if (_stage == Stage::Identifying && GetHAL().serviceCheckProgress() >= 100) {
        _answers = GetHAL().serviceAnswers();
        GetHAL().stopServiceCheck();
        _identity = lan_ports::identify(_ports, _answers, _device.router);
        _stage    = Stage::Done;
        refresh();
        _list->select(0);
    }
}

void AppLanPorts::startIdentifying()
{
    std::vector<ServiceRequest> requests = {{UpnpPort, ServiceQuestion::Upnp}};
    for (const std::uint16_t number : _ports) {
        const auto* port = lan_ports::findPort(number);
        // Nothing is sent to a service that is not known.
        const auto question = port == nullptr ? ServiceQuestion::Listen : port->question;
        if (question != ServiceQuestion::None) {
            requests.push_back({number, question});
        }
    }
    _stage = GetHAL().startServiceCheck(_device.address, std::move(requests)) ? Stage::Identifying : Stage::Failed;
}

void AppLanPorts::stopCheck()
{
    GetHAL().stopPortCheck();
    GetHAL().stopServiceCheck();
    std::vector<std::uint16_t>().swap(_ports);
    std::vector<ServiceAnswer>().swap(_answers);
    _identity = {};
    _stage    = Stage::Done;
}

void AppLanPorts::goBack()
{
    if (_page == Page::Details) {
        showPorts();
    } else if (_page == Page::Ports) {
        stopCheck();
        showRange();
    } else {
        showDevices();
    }
}

void AppLanPorts::showDetails()
{
    _shown_row = _list->selected();
    std::string title;
    std::string text;
    const auto add_answer = [this, &text](std::uint16_t port) {
        for (const auto& answer : _answers) {
            const std::string details = answer.port == port ? lan_ports::readService(answer).details : "";
            text += (details.empty() || text.empty() ? "" : "\n") + details;
        }
    };
    if (_shown_row == 0) {
        title = common::titleOf(_device);
        text  = _identity.kind.empty() ? "Nothing tells what it is."
                                       : "It looks like: " + _identity.kind + "\nGuessed from " + _identity.reason + ".";
        if (!_identity.model.empty()) {
            text += "\nModel: " + _identity.model;
        }
        text += "\nAddress: " + common::addressText(_device);
        add_answer(UpnpPort);
    } else {
        const std::uint16_t port  = _ports[_shown_row - 1];
        const std::string service = serviceOf(port);
        title                     = "Port " + std::to_string(port);
        add_answer(port);
        const bool silent = text.empty();
        text = (service.empty() ? "Usually: not known" : "Usually: " + service) + (silent ? "" : "\n") + text;
        if (silent) {
            const auto* known = lan_ports::findPort(port);
            text += known != nullptr && known->question == ServiceQuestion::None
                        ? "\nIt was not asked, only found open."
                        : "\nIt says nothing about itself.";
        }
    }
    _list.reset();
    _page = Page::Details;
    _text = std::make_unique<::view::TextView>(Theme);
    _text->show(common::plainText(title, false), text, "Red key to go back");
}

void AppLanPorts::refreshPorts()
{
    const bool checking    = _stage == Stage::Checking;
    const bool identifying = _stage == Stage::Identifying;
    std::vector<::view::ListRow> rows;
    if (_stage == Stage::Done) {
        const std::string model = ::view::asciiText(_identity.model);
        rows.push_back({_identity.kind.empty() ? "Unknown device" : _identity.kind,
                        model.empty() ? (_ports.empty() ? "No open ports" : "What it looks like") : model, -1});
    }
    for (const std::uint16_t port : checking ? GetHAL().openPorts() : _ports) {
        const auto answer = std::find_if(_answers.begin(), _answers.end(),
                                         [port](const ServiceAnswer& other) { return other.port == port; });
        const std::string name =
            answer == _answers.end() ? "" : ::view::asciiText(lan_ports::readService(*answer).name);
        rows.push_back({"Port " + std::to_string(port), name.empty() ? serviceOf(port) : name, -1});
    }
    const int progress = checking ? GetHAL().portCheckProgress() : GetHAL().serviceCheckProgress();
    _list->setHeader(checking || identifying
                         ? (checking ? "Checking " : "Identifying ") + std::to_string(progress) + "%"
                         : common::titleOf(_device),
                     checking || identifying);
    _list->setMessage(checking ? "Checking..." : (identifying ? "Identifying..." : "No open ports"));
    _list->setRows(std::move(rows));
}

void AppLanPorts::refresh()
{
    _refreshed_at = GetHAL().millis();
    if (_page == Page::Ports) {
        refreshPorts();
        return;
    }
    std::vector<::view::ListRow> rows;
    if (_page == Page::Range) {
        rows.push_back({"Common ports", std::to_string(lan_ports::Ports.size()) + " ports, seconds", -1});
        rows.push_back({"Ports 1 to 1024", "Up to three minutes", -1});
        _list->setHeader(common::titleOf(_device), false);
        _list->setRows(std::move(rows));
        return;
    }

    if (_searching) {
        _devices   = GetHAL().lanDevices();
        _searching = GetHAL().lanScanProgress() < 100;
    }
    for (const auto& device : _devices) {
        const std::string kind = common::kindOf(device);
        rows.push_back({common::titleOf(device), common::addressText(device) + (kind.empty() ? "" : ", " + kind), -1});
    }
    _list->setHeader(_searching ? "Searching " + std::to_string(GetHAL().lanScanProgress()) + "%" : "Choose a device",
                     _searching);
    _list->setMessage(_searching ? "Searching..." : "Nothing here");
    _list->setRows(std::move(rows));
}

void AppLanPorts::drawMessage() const
{
    using State  = common::Connection::State;
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.text);
    if (_page == Page::Consent) {
        canvas.drawString("Check services on", 120, 62);
        gfx::fillSmoothRoundRect(canvas, 20, 84, 200, 46, 16, Theme.surface);
        canvas.setBaseColor(Theme.surface);
        const std::string name = GetHAL().getWifiStatus().ssid;
        canvas.drawString(::view::fitText(canvas, &TitleFont, name.empty() ? "this network" : name, 176).c_str(), 120,
                          107);
        canvas.setBaseColor(Theme.background);
        canvas.setFont(&SmallFont);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("Only on networks you own", 120, 156);
        canvas.drawString("or may explore", 120, 178);
        canvas.drawString("OK to start", 120, 212);
        return;
    }
    const State state  = _connection.state();
    const bool stopped = state == State::Failed || state == State::NotSetUp;
    canvas.drawString(_connection.message(), 120, stopped ? 104 : 120);
    if (stopped) {
        canvas.setFont(&SmallFont);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("OK to retry", 120, 138);
    }
}
