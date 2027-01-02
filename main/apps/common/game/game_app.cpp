/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "game_app.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/frame_log/frame_log.h>
#include <apps/common/scores/score_book.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdlib>
#include <hal/hal.h>
#include <mooncake_log.h>

namespace {

constexpr int ScreenSize = 240;
constexpr int HeaderY    = 21;
constexpr int CardWidth  = 184;
constexpr int CardHeight = 126;
constexpr int CardY      = 62;
// Time lost by a slow frame is not played back all at once.
constexpr std::uint32_t MaximumFrameMs = 100;
// Keeps the last presses of a game from starting the next one.
constexpr std::uint32_t RestartAfterMs = 600;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ScoreFont{&font_noto_sans_semibold_32};

}  // namespace

namespace game {

std::uint32_t random(std::uint32_t limit)
{
    // Rejecting the last incomplete group keeps the values equally likely.
    const std::uint32_t maximum = UINT32_MAX - UINT32_MAX % limit;
    std::uint32_t value         = 0;
    do {
        value = GetHAL().randomU32();
    } while (value >= maximum);
    return value % limit;
}

GameApp::GameApp(const GameInfo& info) : _info(info)
{
    auto& app_info    = setAppInfo();
    app_info.name     = _info.name;
    app_info.icon     = const_cast<gfx_image_dsc_t*>(_info.icon);
    app_info.userData = &_info.theme.background;
    auto& options     = _card.springOptions();

    options.visualDuration = 0.35F;
    options.bounce         = 0.3F;
}

void GameApp::onCreate()
{
    mclog::tagInfo(_info.name, "on create");
}

void GameApp::onOpen()
{
    mclog::tagInfo(_info.name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(_info.name, "failed to activate GFX renderer");
        close();
        return;
    }

    _record.reset();
    const std::string saved = GetHAL().loadAppText(_info.recordKey);
    if (!saved.empty()) {
        _record = std::atoi(saved.c_str());
    }
    _key_manager = {};
    _new_record  = false;
    frame_log::meter().reset();
    _last_frame = 0;
    _game       = createGame();
    _game->start();
    _resumed = _info.savedKey[0] != '\0' && _game->load(GetHAL().loadAppText(_info.savedKey));
    _state   = State::Ready;
    showCard();
}

void GameApp::onRunning()
{
    if (_game == nullptr) {
        return;
    }

    const std::uint32_t now = GetHAL().millis();
    frame_log::meter().turn(frame_log::clockNow());
    duo::feel::update(now);
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }

    if (_state == State::Playing) {
        const bool used = event != input::KeyEvent::None && _game->input(event);
        if (!used && event == input::KeyEvent::OkPressed) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _state = State::Paused;
            // The device may be turned off now.
            saveGame();
            showCard();
        }
    } else if ((event == input::KeyEvent::Previous || event == input::KeyEvent::Next) && choosing() &&
               (_state == State::Ready || now - _over_since >= RestartAfterMs)) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _game->choose(event == input::KeyEvent::Next ? 1 : -1);
        if (_state == State::Ready) {
            // What is behind the card is already the next game.
            _game->start();
        }
        _dirty = true;
    } else if (event == input::KeyEvent::OkPressed && (_state != State::Over || now - _over_since >= RestartAfterMs)) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_state == State::Over) {
            _game->start();
        }
        play(now);
    }

    if (_state == State::Playing) {
        _accumulated += std::min(now - _last_tick, MaximumFrameMs);
        _last_tick = now;
        while (_accumulated >= StepMs && !_game->over()) {
            _accumulated -= StepMs;
            _game->step();
        }
        if (_game->over()) {
            finish(now);
        }
    }

    _card.update(static_cast<float>(now) / 1000.0F);
    const bool card_moving = _state != State::Playing && !_card.done();
    const bool moving      = _state == State::Playing && _game->animating();
    if (_dirty || card_moving || moving || event != input::KeyEvent::None) {
        _dirty = card_moving || moving;
        {
            const frame_log::Timed timed(frame_log::Part::Drawing);
            draw();
        }
        {
            const frame_log::Timed timed(frame_log::Part::Display);
            GetHAL().presentGfx();
        }
        if (_state == State::Playing) {
            _game->presented();
        }
    }
    if (moving) {
        screen_off::stayOn();
        countFrame(now);
    } else {
        _last_frame = 0;
    }
}

void GameApp::onClose()
{
    mclog::tagInfo(_info.name, "on close");
    if (!frame_log::meter().empty()) {
        frame_log::meter().save(_info.name);
        mclog::tagInfo(_info.name, "{} fps", frame_log::meter().framesPerSecond());
    }
    duo::feel::stop();
    if (_game != nullptr && _state == State::Playing) {
        saveGame();
    }
    _game.reset();
}

void GameApp::saveGame() const
{
    if (_info.savedKey[0] != '\0' && !GetHAL().saveAppText(_info.savedKey, _game->save())) {
        mclog::tagWarn(_info.name, "failed to save the game");
    }
}

void GameApp::play(std::uint32_t now)
{
    _state       = State::Playing;
    _new_record  = false;
    _last_tick   = now;
    _accumulated = 0;
    _dirty       = true;
}

void GameApp::finish(std::uint32_t now)
{
    const int score = _game->score();
    _news           = scores::gameEnded(_info.name, score);
    _new_record     = !_record || (_info.lowerIsBetter ? score < *_record : score > *_record);
    if (!_info.lowerIsBetter && score == 0) {
        _new_record = false;
    }
    if (_new_record) {
        _record = score;
        GetHAL().saveAppText(_info.recordKey, std::to_string(score));
    }
    if (_info.savedKey[0] != '\0') {
        GetHAL().saveAppText(_info.savedKey, "");
    }
    audio::play_ui_sfx(_new_record || !_news.empty() ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
    _state      = State::Over;
    _over_since = now;
    showCard();
}

bool GameApp::choosing() const
{
    return ((_state == State::Ready && !_resumed) || _state == State::Over) && !_game->choice().empty();
}

void GameApp::showCard()
{
    _card.teleport(0.0F);
    _card.move(1.0F);
    _dirty = true;
}

void GameApp::countFrame(std::uint32_t now)
{
    if (_last_frame != 0) {
        frame_log::meter().count(now - _last_frame);
    }
    _last_frame = now;
}

void GameApp::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(_info.theme.background);
    const float progress =
        _state == State::Playing ? static_cast<float>(_accumulated) / static_cast<float>(StepMs) : 0.0F;
    _game->draw(canvas, progress);
    if (!_info.ownHeader) {
        drawHeader(canvas);
    }
    if (_state != State::Playing) {
        drawCard(canvas);
    }
}

void GameApp::drawHeader(lgfx::LGFX_Sprite& canvas) const
{
    canvas.setFont(&HeaderFont);
    canvas.setBaseColor(_info.theme.background);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.setTextColor(_info.theme.text);
    canvas.drawString(_game->scoreText(_game->score()).c_str(), 20, HeaderY);
    std::string status = _game->status();
    if (status.empty() && _record) {
        status = "Best " + _game->scoreText(*_record);
    }
    canvas.setTextDatum(lgfx::textdatum_t::middle_right);
    canvas.setTextColor(_info.theme.secondary);
    canvas.setFont(&SmallFont);
    canvas.drawString(status.c_str(), ScreenSize - 20, HeaderY);
}

void GameApp::drawCard(lgfx::LGFX_Sprite& canvas)
{
    std::string caption = _info.hint;
    std::string title   = _info.name;
    std::string footer  = "OK to play";
    bool large          = false;
    if (_state == State::Ready && _resumed) {
        caption = "Your last game";
        footer  = "OK to go on";
    } else if (_state == State::Paused) {
        caption = "Paused";
        footer  = "OK to go on";
    } else if (_state == State::Over) {
        caption = !_news.empty() ? _news
                  : _new_record  ? "New record!"
                                 : (_record ? "Best " + _game->scoreText(*_record) : "Game over");
        title   = _game->scoreText(_game->score());
        footer  = "OK to retry";
        large   = true;
    }

    const int x = (ScreenSize - CardWidth) / 2;
    const int y = CardY + static_cast<int>(std::lround((1.0F - _card.directValue()) * 60.0F));
    gfx::fillSmoothRoundRect(canvas, x - 5, y - 5, CardWidth + 10, CardHeight + 10, 27, _info.theme.accent);
    gfx::fillSmoothRoundRect(canvas, x, y, CardWidth, CardHeight, 22, _info.theme.surface);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(_info.theme.surface);
    canvas.setTextColor(_info.theme.secondary);
    canvas.setFont(&SmallFont);
    canvas.drawString(caption.c_str(), ScreenSize / 2, y + 26);
    canvas.drawString(footer.c_str(), ScreenSize / 2, y + 100);
    canvas.setTextColor(_info.theme.text);
    canvas.setFont(large ? &ScoreFont : &TitleFont);
    canvas.drawString(title.c_str(), ScreenSize / 2, y + 62);
    if (choosing()) {
        // Under the card.
        const int line = y + CardHeight + 27;
        gfx::fillSmoothRoundRect(canvas, x - 5, line - 15, CardWidth + 10, 30, 15, _info.theme.text);
        canvas.fillTriangle(x + 14, line - 6, x + 14, line + 6, x + 6, line, _info.theme.surface);
        canvas.fillTriangle(x + CardWidth - 14, line - 6, x + CardWidth - 14, line + 6, x + CardWidth - 6, line,
                            _info.theme.surface);
        canvas.setBaseColor(_info.theme.text);
        canvas.setTextColor(_info.theme.surface);
        canvas.setFont(&SmallFont);
        canvas.drawString(_game->choice().c_str(), ScreenSize / 2, line);
    }
}

}  // namespace game
