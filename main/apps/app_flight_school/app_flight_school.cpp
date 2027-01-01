/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_flight_school.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_launcher/next_app.h>
#include <apps/common/audio/audio.h>
#include <apps/common/scores/score_book.h>
#include <apps/common/scores/score_view.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using scores::FlightLessons;

namespace {

constexpr motion_game::Theme Theme = {
    .background = 0xCFE3F7,
    .surface    = 0xF8FCFF,
    .text       = 0x2E4F78,
    .secondary  = 0x6687AC,
    .accent     = 0x4E8FCB,
};
constexpr std::uint32_t Wings = 0xF8C94E;

}  // namespace

AppFlightSchool::AppFlightSchool() : _theme_color(Theme.background)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Flight School";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_flight_school);
    app_info.userData = &_theme_color;
}

void AppFlightSchool::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppFlightSchool::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _passed      = scores::loadFlightLessons();
    _shown       = std::min(_passed, FlightLessons.size() - 1);
    _dirty       = true;
}

void AppFlightSchool::onRunning()
{
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        const bool next = event == input::KeyEvent::Next;
        if (next ? _shown + 1 < FlightLessons.size() : _shown > 0) {
            audio::play_ui_sfx(audio::UiSfx::Navigate);
            _shown += next ? 1 : -1;
            _dirty = true;
        } else {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
    } else if (event == input::KeyEvent::OkPressed) {
        if (_shown > _passed) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
            return;
        }
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        launcher::openNext(FlightLessons[_shown].app, getAppInfo().name);
        close();
        return;
    }
    if (_dirty) {
        _dirty = false;
        draw();
        GetHAL().presentGfx();
    }
}

void AppFlightSchool::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
}

void AppFlightSchool::draw() const
{
    const auto& lesson = FlightLessons[_shown];
    const auto* game   = scores::findGame(lesson.app);
    const bool locked  = _shown > _passed;

    scores::GoalCard card;
    card.header  = scores::flightRank(_passed);
    card.app     = lesson.app;
    card.title   = std::to_string(_shown + 1) + ". " + lesson.title;
    card.goal    = game == nullptr ? "" : scores::goalText(*game, lesson.target);
    card.button  = locked ? "Pass the others first" : (_shown < _passed ? "OK to fly again" : "OK to fly");
    card.done    = _shown < _passed;
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    scores::drawGoal(canvas, Theme, card);

    // The lessons on both sides of the picture, from the bottom up as a climb.
    for (std::size_t index = 0; index < FlightLessons.size(); ++index) {
        const int x = index < 6 ? 28 : 212;
        const int y = 148 - static_cast<int>(index % 6) * 20;
        if (index == _shown) {
            gfx::fillSmoothCircle(canvas, x, y, 8, Theme.text);
        }
        gfx::fillSmoothCircle(canvas, x, y, 5,
                              index < _passed ? Wings : (index == _passed ? Theme.accent : Theme.surface));
    }
}
