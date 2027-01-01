/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_qr.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/qr_view/qr_view.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using qr::Theme;

namespace {

constexpr char SavedKey[] = "qr_codes";
constexpr int CodeCount   = 3;
constexpr int CenterX     = 120;

constexpr const char* Titles[CodeCount] = {"Guest Wi-Fi", "Contact", "Link"};

}  // namespace

AppQr::AppQr()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "QR Codes";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_qr);
    app_info.userData = &_theme_color;
}

void AppQr::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppQr::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _codes       = qr::load(GetHAL().loadAppText(SavedKey));
    _page        = Page::Codes;
    _shown       = 0;
    _dirty       = true;
}

void AppQr::onRunning()
{
    const auto event = _key_manager.update();
    if (_page == Page::Edit) {
        updateEditing(event);
    } else if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    } else if (event == input::KeyEvent::Previous || event == input::KeyEvent::Next) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _shown = (_shown + (event == input::KeyEvent::Next ? 1 : CodeCount - 1)) % CodeCount;
        _dirty = true;
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        startEditing();
    }

    const bool toast_moving = ::view::getToastManager().update(GetHAL().millis());
    if (_dirty || toast_moving) {
        _dirty = false;
        draw();
        ::view::getToastManager().draw(GetHAL().gfxCanvas(), Theme.background);
        GetHAL().presentGfx();
    }
}

void AppQr::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    stopEditing();
    _codes = {};
    ::view::getToastManager().clear();
}

/* ---------------------------------- Edit ---------------------------------- */

void AppQr::startEditing()
{
    _page = Page::Edit;
    _address.clear();
    _dirty = true;
    _connection.start();
}

void AppQr::stopEditing()
{
    GetHAL().stopWebForm();
    _connection.stop();
    _received.reset();
    _address.clear();
    _page  = Page::Codes;
    _dirty = true;
}

void AppQr::updateEditing(input::KeyEvent event)
{
    using State = common::Connection::State;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        stopEditing();
        return;
    }

    const State before = _connection.state();
    const State state  = _connection.update();
    if (state != before) {
        _dirty = true;
        if (state == State::Failed) {
            GetHAL().stopWebForm();
            _address.clear();
        }
    }
    if (event == input::KeyEvent::OkPressed && (state == State::Failed || state == State::NotSetUp)) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        startEditing();
        return;
    }
    if (state == State::Connected && _address.empty()) {
        // The address arrives shortly after the connection.
        auto received = std::make_shared<Received>();
        _address = GetHAL().startWebForm(qr::formPage(_codes), [received, codes = _codes](const std::string& body) {
            qr::Codes changed = codes;
            std::string problem;
            const bool success = qr::applyForm(body, changed, problem);
            if (success) {
                std::lock_guard<std::mutex> lock(received->mutex);
                received->codes = std::move(changed);
                received->ready = true;
            }
            return qr::answerPage(success, problem);
        });
        if (!_address.empty()) {
            _received = std::move(received);
            _dirty    = true;
        }
    }

    if (_received == nullptr) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(_received->mutex);
        if (!_received->ready) {
            return;
        }
        _codes = _received->codes;
    }
    const bool saved = GetHAL().saveAppText(SavedKey, qr::save(_codes));
    audio::play_ui_sfx(saved ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
    stopEditing();
    ::view::pop_a_toast(saved ? "Saved" : "Not saved", saved ? ::view::ToastType::Success : ::view::ToastType::Error);
}

/* ---------------------------------- View ---------------------------------- */

void AppQr::draw()
{
    if (_page == Page::Edit) {
        const bool waiting = _connection.state() == common::Connection::State::Connecting ||
                             _connection.state() == common::Connection::State::Connected;
        drawCode(_address, _address.empty() ? _connection.message() : "Scan to edit",
                 _address.empty() ? (waiting ? "" : "OK to retry") : "Same Wi-Fi as this device", -1);
        return;
    }
    const std::string texts[CodeCount]  = {qr::wifiText(_codes), qr::contactText(_codes), qr::linkText(_codes)};
    const std::string* names[CodeCount] = {&_codes.wifiName, &_codes.contactName, &_codes.link};
    const bool empty                    = texts[_shown].empty();
    drawCode(texts[_shown], empty ? Titles[_shown] : *names[_shown], empty ? "OK to add" : "", _shown);
}

void AppQr::drawCode(const std::string& text, const std::string& title, const std::string& hint, int dot)
{
    ::view::drawQrPage(Theme, text, title, hint);
    auto& canvas = GetHAL().gfxCanvas();
    for (int index = 0; dot >= 0 && index < CodeCount; ++index) {
        gfx::fillSmoothCircle(canvas, CenterX + (index - 1) * 14, 229, 4, index == dot ? Theme.accent : Theme.track);
    }
}
