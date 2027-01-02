/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "motion_game_app.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/gfx/image.h>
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
constexpr int Center     = ScreenSize / 2;
constexpr int CardWidth  = 184;
constexpr int CardHeight = 132;
constexpr int CardY      = 54;
constexpr int IconTile   = 112;

constexpr std::uint32_t IconBackground = 0xF4F4F5;
// Time lost by a slow frame is not played back all at once.
constexpr float LongestFrame = 0.1F;
// Longer than this something else was on the screen, such as an alarm.
constexpr std::uint32_t InterruptedMs = 600;
constexpr std::uint32_t PauseHoldMs   = 1000;
// Keeps the last presses of a game from starting the next one.
constexpr std::uint32_t RestartAfterMs = 600;
constexpr std::uint32_t CalibrationMs  = 500;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ScoreFont{&font_noto_sans_semibold_32};

void write(lgfx::LGFX_Sprite& canvas, const char* text, int y, const lgfx::LVGLFont& font, std::uint32_t color,
           std::uint32_t background)
{
    canvas.setFont(&font);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text, Center, y);
}

}  // namespace

namespace motion_game {

MotionGameApp::MotionGameApp(const GameInfo& info) : _info(info)
{
    auto& app_info    = setAppInfo();
    app_info.name     = _info.name;
    app_info.icon     = const_cast<gfx_image_dsc_t*>(_info.icon);
    app_info.userData = &_info.theme.background;
    auto& options     = _card.springOptions();

    options.visualDuration = 0.35F;
    options.bounce         = 0.3F;
    options.restDelta      = 0.002F;
    options.restSpeed      = 0.02F;
}

void MotionGameApp::onCreate()
{
    mclog::tagInfo(_info.name, "on create");
}

void MotionGameApp::onOpen()
{
    mclog::tagInfo(_info.name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(_info.name, "failed to activate GFX renderer");
        close();
        return;
    }
    _record.reset();
    if (hasRecord()) {
        const std::string saved = GetHAL().loadAppText(_info.recordKey);
        if (!saved.empty()) {
            _record = std::atoi(saved.c_str());
        }
    }
    _title_page     = 0;
    _inverted_pitch = _info.pitchOption && motion::loadInvertedPitch();
    _key_manager    = {};
    _new_record     = false;
    frame_log::meter().reset();
    _game = createGame();
    show(State::Title, GetHAL().millis());
}

void MotionGameApp::onRunning()
{
    if (_game == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    frame_log::meter().turn(frame_log::clockNow());
    duo::feel::update(now);
    const int pages = _game->titlePages();
    _game->idle();
    // There is a page that was not there.
    _dirty           = _dirty || (_state == State::Title && _game->titlePages() != pages);
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    // Also in pause: the angle follows the device.
    if (_state == State::Calibrating || _state == State::Playing || _state == State::Paused) {
        if (const frame_log::Timed timed(frame_log::Part::Sensor); !_sensor.update()) {
            show(State::NoSensor, now);
        }
    }
    if (_state == State::Playing) {
        play(now, event);
    } else if (event == input::KeyEvent::OkPressed) {
        press(now);
    } else if (_state == State::Title && (event == input::KeyEvent::Previous || event == input::KeyEvent::Next)) {
        turnPage(event == input::KeyEvent::Next ? 1 : -1);
    } else if (_state == State::Hint && _info.pitchOption &&
               (event == input::KeyEvent::Previous || event == input::KeyEvent::Next)) {
        _inverted_pitch = !_inverted_pitch;
        motion::saveInvertedPitch(_inverted_pitch);
        audio::play_ui_sfx(audio::UiSfx::Navigate);
    } else if (_state == State::Calibrating && !_sensor.input().calibrating() && now - _since >= CalibrationMs) {
        audio::play_effect({audio::EffectShape::Triangle, 660.0F, 990.0F, 0.12F, 0.25F, 0.0F});
        _sensor.input().resetAngle();
        _game->start();
        show(State::Playing, now);
    }

    _card.update(static_cast<float>(now) / 1000.0F);
    const bool playing = _state == State::Playing;
    const bool moving  = playing || _state == State::Hint || _state == State::Calibrating;
    if (_dirty || moving || !_card.done()) {
        _dirty = !_card.done();
        {
            const frame_log::Timed timed(frame_log::Part::Drawing);
            draw(now);
        }
        {
            const frame_log::Timed timed(frame_log::Part::Display);
            GetHAL().presentGfx();
        }
    }
    if (playing) {
        if (!_game->resting()) {
            screen_off::stayOn();
        }
        countFrame(now);
    } else {
        _last_frame = 0;
    }
}

void MotionGameApp::onClose()
{
    mclog::tagInfo(_info.name, "on close");
    if (!frame_log::meter().empty()) {
        frame_log::meter().save(_info.name);
        mclog::tagInfo(_info.name, "{} fps", frame_log::meter().framesPerSecond());
        GetHAL().logMemory(_info.name);
    }
    duo::feel::stop();
    if (_game != nullptr) {
        _game->save();
    }
    _game.reset();
}

bool MotionGameApp::hasRecord() const
{
    return _info.recordKey[0] != '\0';
}

void MotionGameApp::turnPage(int direction)
{
    const int page = _title_page + direction;
    if (_game->titlePages() == 0) {
        return;
    }
    if (page < 0 || page > _game->titlePages()) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Navigate);
    _title_page = page;
    _dirty      = true;
}

void MotionGameApp::show(State state, std::uint32_t now)
{
    _state      = state;
    _since      = now;
    _dirty      = true;
    _last_tick  = now;
    _pending    = 0.0F;
    _ok         = false;
    _tapped     = false;
    _previous   = false;
    _next       = false;
    _last_frame = 0;
    // A press that started before does not pause.
    _held_since.reset();
    if (state == State::Playing) {
        // Nor does a flick made in pause count.
        _sensor.input().takeFlick();
    }
    if (state == State::Paused || state == State::Over || state == State::NoSensor) {
        _card.teleport(0.0F);
        _card.move(1.0F);
    } else {
        _card.teleport(1.0F);
    }
}

void MotionGameApp::press(std::uint32_t now)
{
    if (_state == State::Calibrating || (_state == State::Over && now - _since < RestartAfterMs)) {
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    if (_state == State::Title) {
        _game->choosePage(_title_page);
        show(State::Hint, now);
    } else if (_state == State::Paused) {
        show(State::Playing, now);
    } else {
        _sensor.start();
        show(State::Calibrating, now);
    }
}

void MotionGameApp::play(std::uint32_t now, input::KeyEvent event)
{
    const std::uint32_t elapsed = now - _last_tick;
    _last_tick                  = now;

    const bool held = GetHAL().btnA.isPressed();
    if (event == input::KeyEvent::OkPressed) {
        _ok         = true;
        _held_since = now;
    } else if (!held && _held_since) {
        _tapped = true;
        _held_since.reset();
    }
    _previous        = _previous || event == input::KeyEvent::Previous;
    _next            = _next || event == input::KeyEvent::Next;
    const bool pause = _info.pauseWithArrows ? GetHAL().btnB.isPressed() && GetHAL().btnC.isPressed()
                                             : _held_since && now - *_held_since >= PauseHoldMs;
    if (elapsed >= InterruptedMs || pause) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        show(State::Paused, now);
        return;
    }

    _pending += std::min(static_cast<float>(elapsed) / 1000.0F, LongestFrame);
    while (_pending >= StepSeconds && !_game->over()) {
        _pending -= StepSeconds;
        _game->step({_sensor.input(), _ok, _previous, _next, _tapped, held, _inverted_pitch});
        _ok       = false;
        _tapped   = false;
        _previous = false;
        _next     = false;
    }
    if (_game->over()) {
        finish(now);
    }
}

void MotionGameApp::finish(std::uint32_t now)
{
    const int score = _game->score();
    _news           = scores::gameEnded(_info.name, score);
    _new_record     = hasRecord() && score > _record.value_or(0);
    if (_new_record) {
        _record = score;
        if (!GetHAL().saveAppText(_info.recordKey, std::to_string(score))) {
            mclog::tagWarn(_info.name, "failed to save the record");
        }
    }
    _game->save();
    audio::play_ui_sfx(_new_record || !_news.empty() ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
    show(State::Over, now);
}

void MotionGameApp::countFrame(std::uint32_t now)
{
    if (_last_frame != 0) {
        frame_log::meter().count(now - _last_frame);
    }
    _last_frame = now;
}

int MotionGameApp::framesPerSecond() const
{
    return frame_log::meter().framesPerSecond();
}

/* --------------------------------- Drawing -------------------------------- */

void MotionGameApp::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    switch (_state) {
        case State::Title:
            drawTitle(canvas);
            break;
        case State::Hint:
            drawHint(canvas, now);
            break;
        case State::Calibrating:
            drawCalibration(canvas);
            break;
        case State::Playing:
            _game->draw(canvas);
            break;
        case State::Paused:
        case State::Over:
            _game->draw(canvas);
            drawCard(canvas);
            break;
        case State::NoSensor:
            canvas.fillScreen(_info.theme.background);
            drawCard(canvas);
            break;
    }
}

void MotionGameApp::drawTitle(lgfx::LGFX_Sprite& canvas) const
{
    if (_title_page > 0) {
        _game->drawTitlePage(canvas, _title_page - 1);
        return;
    }
    const auto& theme = _info.theme;
    canvas.fillScreen(theme.background);
    gfx::fillSmoothRoundRect(canvas, Center - IconTile / 2, 22, IconTile, IconTile, 26, IconBackground);
    const auto& icon = *_info.icon;
    gfx::drawImage(canvas, icon, Center - icon.width / 2, 22 + (IconTile - icon.height) / 2);
    write(canvas, _info.name, 156, TitleFont, theme.text, theme.background);
    std::string caption = _info.caption;
    if (hasRecord()) {
        caption = _record ? "Best " + _game->scoreText(*_record) : "No record yet";
    }
    write(canvas, caption.c_str(), 184, SmallFont, theme.secondary, theme.background);
    if (_game->titlePages() > 0) {
        // There is something more on the right.
        canvas.fillTriangle(222, 66, 222, 90, 234, 78, theme.accent);
    }
    write(canvas, "OK to play", 214, SmallFont, theme.text, theme.background);
}

void MotionGameApp::drawHint(lgfx::LGFX_Sprite& canvas, std::uint32_t now)
{
    const auto& theme = _info.theme;
    canvas.fillScreen(theme.background);
    _game->drawHint(canvas, static_cast<float>(now - _since) / 1000.0F);
    if (_info.pitchOption) {
        drawPitch(canvas);
    }
    write(canvas, _info.hint, 190, SmallFont, theme.text, theme.background);
    write(canvas, "OK to start", 216, SmallFont, theme.secondary, theme.background);
}

void MotionGameApp::drawPitch(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Y   = 160;
    const auto& theme = _info.theme;
    gfx::fillSmoothRoundRect(canvas, Center - 100, Y - 13, 200, 26, 13, theme.surface);
    canvas.fillTriangle(Center - 82, Y - 6, Center - 82, Y + 6, Center - 90, Y, theme.accent);
    canvas.fillTriangle(Center + 82, Y - 6, Center + 82, Y + 6, Center + 90, Y, theme.accent);
    write(canvas, _inverted_pitch ? "Pull: nose down" : "Pull: nose up", Y, SmallFont, theme.text, theme.surface);
}

void MotionGameApp::drawCalibration(lgfx::LGFX_Sprite& canvas) const
{
    const auto& theme    = _info.theme;
    const float progress = _sensor.input().calibrationProgress();
    canvas.fillScreen(theme.background);
    gfx::fillSmoothCircle(canvas, Center, 96, 54, theme.surface);
    gfx::fillSmoothCircle(canvas, Center, 96, 10 + static_cast<int>(std::lround(progress * 36.0F)), theme.accent);
    write(canvas, "Hold it still", 182, HeaderFont, theme.text, theme.background);
}

void MotionGameApp::drawCard(lgfx::LGFX_Sprite& canvas)
{
    const auto& theme   = _info.theme;
    std::string caption = "Paused";
    std::string title   = _info.name;
    const char* button  = "Go on";
    if (_state == State::Over) {
        caption = !_news.empty() ? _news : (_new_record ? "New record!" : _game->summary());
        title   = _game->scoreText(_game->score());
        button  = "Again";
    } else if (_state == State::NoSensor) {
        caption = "No motion sensor";
        button  = "Again";
    } else if (framesPerSecond() > 0) {
        caption += ", " + std::to_string(framesPerSecond()) + " fps";
    }

    const int x = Center - CardWidth / 2;
    const int y = CardY + static_cast<int>(std::lround((1.0F - _card.directValue()) * 60.0F));
    gfx::fillSmoothRoundRect(canvas, x - 5, y - 5, CardWidth + 10, CardHeight + 10, 27, theme.accent);
    gfx::fillSmoothRoundRect(canvas, x, y, CardWidth, CardHeight, 22, theme.surface);
    write(canvas, caption.c_str(), y + 24, SmallFont, theme.secondary, theme.surface);
    write(canvas, title.c_str(), y + 58, _state == State::Over ? ScoreFont : TitleFont, theme.text, theme.surface);
    gfx::fillSmoothRoundRect(canvas, Center - 50, y + 86, 100, 34, 17, theme.accent);
    write(canvas, button, y + 103, SmallFont, 0xFFFFFF, theme.accent);
}

}  // namespace motion_game
