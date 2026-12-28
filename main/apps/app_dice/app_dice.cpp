/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_dice.h"

#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>

AppDice::AppDice()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Dice";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_dice);
    app_info.userData = &_theme_color;
}

void AppDice::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppDice::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    const std::uint32_t now = GetHAL().millis();
    _key_manager            = {};
    _shake.wait(now);
    _view = std::make_unique<dice::DiceView>();
    _view->init(now);
}

void AppDice::onRunning()
{
    if (_view == nullptr) {
        return;
    }

    const std::uint32_t now = GetHAL().millis();
    bool roll               = false;
    switch (_key_manager.update()) {
        case input::KeyEvent::Home:
            audio::play_ui_sfx(audio::UiSfx::Back);
            close();
            return;
        case input::KeyEvent::Previous:
            changeCount(-1);
            break;
        case input::KeyEvent::Next:
            changeCount(1);
            break;
        case input::KeyEvent::OkPressed:
            roll = true;
            break;
        default:
            break;
    }

    if ((_shake.update(now) || roll) && !_view->rolling()) {
        _view->roll(now);
    }
    if (_view->rolling()) {
        _shake.wait(now);
        screen_off::stayOn();
    }
    _view->update(now);
}

void AppDice::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _view.reset();
}

void AppDice::changeCount(int direction)
{
    if (_view->rolling()) {
        return;
    }
    audio::play_ui_sfx(_view->setCount(_view->count() + direction) ? audio::UiSfx::Navigate : audio::UiSfx::Boundary);
}
