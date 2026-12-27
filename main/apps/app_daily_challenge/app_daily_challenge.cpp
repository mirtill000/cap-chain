/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_daily_challenge.h"

#include <M5GFX.h>
#include <apps/app_launcher/next_app.h>
#include <apps/common/audio/audio.h>
#include <apps/common/scores/score_book.h>
#include <apps/common/scores/score_view.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

namespace {

constexpr std::uint32_t CheckMs = 5000;

constexpr motion_game::Theme Theme = {
    .background = 0xFFD9C7,
    .surface    = 0xFFF8F3,
    .text       = 0x8A4229,
    .secondary  = 0xB5745B,
    .accent     = 0xE07A55,
};

}  // namespace

AppDailyChallenge::AppDailyChallenge() : _theme_color(Theme.background)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Daily Challenge";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_daily_challenge);
    app_info.userData = &_theme_color;
}

void AppDailyChallenge::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppDailyChallenge::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _day         = scores::today();
    _daily       = scores::loadDaily();
    _checked_at  = GetHAL().millis();
    _dirty       = true;
}

void AppDailyChallenge::onRunning()
{
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    if (now - _checked_at >= CheckMs) {
        _checked_at    = now;
        const auto day = scores::today();
        _dirty         = _dirty || day != _day;
        _day           = day;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        launcher::openNext(scores::AllGames[scores::challengeOf(_day).game].app, getAppInfo().name);
        close();
        return;
    }
    if (_dirty) {
        _dirty = false;
        draw();
        GetHAL().presentGfx();
    }
}

void AppDailyChallenge::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
}

void AppDailyChallenge::draw() const
{
    const auto goal   = scores::challengeOf(_day);
    const auto& game  = scores::AllGames[goal.game];
    const auto best   = _daily.bestOn(_day);
    const int streak  = _daily.streakOn(_day);
    const bool done   = _daily.done(_day);
    std::string count = streak == 1 ? "1 day" : std::to_string(streak) + " days in a row";

    scores::GoalCard card;
    card.header  = streak > 0 ? count : "Today's challenge";
    card.app     = game.app;
    card.title   = game.app;
    card.goal    = scores::goalText(game, goal.target);
    card.note    = best ? "Best today " + scores::scoreText(game, *best) : "";
    card.button  = done ? "Done! Back tomorrow" : "OK to play";
    card.done    = done;
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    scores::drawGoal(canvas, Theme, card);
}
