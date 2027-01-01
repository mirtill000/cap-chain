/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_trophies.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_launcher/next_app.h>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/scores/score_book.h>
#include <apps/common/scores/score_view.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using motion_game::write;
using scores::AllGames;
using scores::Medal;

namespace {

constexpr int Middle = 120;
constexpr int Pages  = static_cast<int>(AllGames.size()) + 1;

constexpr motion_game::Theme Theme = {
    .background = 0xFBE8B6,
    .surface    = 0xFFFBEF,
    .text       = 0x73561A,
    .secondary  = 0xA2844A,
    .accent     = 0xE2B04A,
};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ScoreFont{&font_noto_sans_semibold_32};

}  // namespace

AppTrophies::AppTrophies() : _theme_color(Theme.background)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Trophies";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_trophies);
    app_info.userData = &_theme_color;
}

void AppTrophies::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppTrophies::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    for (std::size_t index = 0; index < AllGames.size(); ++index) {
        _best[index] = scores::bestOf(AllGames[index]);
    }
    _dirty = true;
}

void AppTrophies::onRunning()
{
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat) {
        turnPage(1);
    } else if (event == input::KeyEvent::Previous || event == input::KeyEvent::PreviousRepeat) {
        turnPage(-1);
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_page == 0) {
            turnPage(1);
        } else {
            // This page is shown again after the game.
            launcher::openNext(AllGames[static_cast<std::size_t>(_page - 1)].app, getAppInfo().name);
            close();
            return;
        }
    }
    if (_dirty) {
        _dirty = false;
        draw();
        GetHAL().presentGfx();
    }
}

void AppTrophies::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
}

void AppTrophies::turnPage(int direction)
{
    audio::play_ui_sfx(audio::UiSfx::Navigate);
    _page  = (_page + direction + Pages) % Pages;
    _dirty = true;
}

void AppTrophies::draw() const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    _page == 0 ? drawSummary() : drawGame(static_cast<std::size_t>(_page - 1));

    // A shelf with a dot for each game.
    constexpr int Gap = 11;
    const int left    = Middle - Gap * (static_cast<int>(AllGames.size()) - 1) / 2;
    for (int index = 0; index < static_cast<int>(AllGames.size()); ++index) {
        const auto place = static_cast<std::size_t>(index);
        const auto medal = scores::medalFor(AllGames[place], _best[place]);
        if (index == _page - 1) {
            gfx::fillSmoothCircle(canvas, left + index * Gap, 226, 6, Theme.text);
        }
        gfx::fillSmoothCircle(canvas, left + index * Gap, 226, 4,
                              medal == Medal::None ? Theme.surface : scores::colorOf(medal));
    }
}

void AppTrophies::drawSummary() const
{
    auto& canvas  = GetHAL().gfxCanvas();
    int counts[4] = {};
    for (std::size_t index = 0; index < AllGames.size(); ++index) {
        ++counts[static_cast<std::size_t>(scores::medalFor(AllGames[index], _best[index]))];
    }
    write(canvas, "Trophies", Middle, 26, TitleFont, Theme.text, Theme.background);
    gfx::fillSmoothRoundRect(canvas, 14, 50, 212, 122, 24, Theme.surface);
    for (const auto& [medal, x] :
         {std::pair<Medal, int>{Medal::Silver, 52}, {Medal::Gold, Middle}, {Medal::Bronze, 188}}) {
        const bool gold = medal == Medal::Gold;
        scores::drawMedal(canvas, x, gold ? 102 : 106, gold ? 25 : 20, medal);
        write(canvas, std::to_string(counts[static_cast<std::size_t>(medal)]).c_str(), x, 152, TitleFont, Theme.text,
              Theme.surface);
    }
    const int points = counts[1] + 2 * counts[2] + 3 * counts[3];
    write(canvas, (std::to_string(points) + " of " + std::to_string(3 * AllGames.size()) + " stars").c_str(), Middle,
          194, SmallFont, Theme.secondary, Theme.background);
}

void AppTrophies::drawGame(std::size_t index) const
{
    auto& canvas     = GetHAL().gfxCanvas();
    const auto& game = AllGames[index];
    const auto medal = scores::medalFor(game, _best[index]);
    scores::drawMedal(canvas, Middle, 70, 34, medal);
    write(canvas, game.app, Middle, 132, TitleFont, Theme.text, Theme.background);
    write(canvas, _best[index] ? scores::scoreText(game, *_best[index]).c_str() : "Not played yet", Middle, 164,
          _best[index] ? ScoreFont : SmallFont, _best[index] ? Theme.text : Theme.secondary, Theme.background);
    std::string next = "Gold medal, well done";
    if (const auto target = scores::nextTarget(game, _best[index])) {
        next = std::string(scores::nameOf(static_cast<Medal>(static_cast<int>(medal) + 1))) +
               (game.lowerIsBetter ? " under " : " at ") + scores::scoreText(game, *target);
    }
    write(canvas, next.c_str(), Middle, 197, SmallFont, Theme.secondary, Theme.background);
}
