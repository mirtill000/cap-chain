/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_pet.h"

#include "pet_clock.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cmath>
#include <cstddef>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using pet::Theme;

namespace {

constexpr std::uint32_t FrameMs   = 33;
constexpr std::uint32_t LiveMs    = 1000;
constexpr std::uint32_t ActMs     = 1400;
constexpr std::uint32_t MessageMs = 2200;
// Swings of the cradle that make it fall asleep, and how rested it is when it does not want to.
constexpr int CradleSwings = 5;
constexpr int WellRested   = 85;

constexpr int CenterX      = 120;
constexpr int GroundY      = 154;
constexpr int PetSize      = 84;
constexpr int ButtonCount  = 3;
constexpr int ButtonX      = 11;
constexpr int ButtonY      = 194;
constexpr int ButtonWidth  = 66;
constexpr int ButtonHeight = 35;
constexpr int ButtonStep   = 76;

constexpr std::uint32_t BerryColor = 0xE8788A;
constexpr std::uint32_t BallColor  = 0x7FA8E8;
constexpr std::uint32_t StarColor  = 0xF2B544;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

void sound(audio::EffectShape shape, float from, float to, float seconds, float delay = 0.0F)
{
    audio::play_effect({shape, from, to, seconds, 0.25F, delay});
}

}  // namespace

AppPet::AppPet()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Pet";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_pet);
    app_info.userData = &_theme_color;

    _selector_x.springOptions().visualDuration = 0.35F;
    _selector_x.springOptions().bounce         = 0.3F;
}

void AppPet::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppPet::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    const std::uint32_t now = GetHAL().millis();
    _key_manager            = {};
    _act                    = Act::None;
    _message.clear();
    _selected = 0;
    _selector_x.teleport(ButtonX);
    _pet.load(GetHAL().loadAppText(pet::SavedKey));
    _body    = {};
    _playing = false;
    _sensor.start();
    _sensor.input().startCalibration();
    _moved_at = now;
    _lived_at = now - LiveMs;
    _drawn_at = now - FrameMs;
}

void AppPet::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (now - _lived_at >= LiveMs) {
        _lived_at = now;
        // Without a clock it does not get older.
        const std::int64_t clock = pet::secondsNow(-1);
        if (clock >= 0) {
            _pet.live(clock);
        }
    }
    if (_act != Act::None && now - _act_at >= ActMs) {
        _act = Act::None;
    }
    if (!_message.empty() && now - _message_at >= MessageMs) {
        _message.clear();
    }

    const bool egg = _pet.stage() == pet::Stage::Egg;
    if (event == input::KeyEvent::OkPressed) {
        press(now);
    } else if (!egg && (event == input::KeyEvent::Previous || event == input::KeyEvent::Next)) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _selected = (_selected + (event == input::KeyEvent::Next ? 1 : ButtonCount - 1)) % ButtonCount;
        _selector_x.move(static_cast<float>(ButtonX + _selected * ButtonStep));
    }

    if (now - _moved_at >= FrameMs) {
        move(now);
    }
    if (now - _drawn_at >= FrameMs || event != input::KeyEvent::None) {
        _drawn_at = now;
        _selector_x.update(static_cast<float>(now) / 1000.0F);
        draw(now);
        GetHAL().presentGfx();
    }
}

void AppPet::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    if (_playing) {
        _pet.enjoy(_body.catches());
        _playing = false;
    }
    if (_pet.warmth() > 0) {
        save();
    }
}

void AppPet::save()
{
    if (!GetHAL().saveAppText(pet::SavedKey, _pet.save())) {
        mclog::tagError(getAppInfo().name, "cannot save the pet");
    }
}

void AppPet::begin(Act act, std::string message, std::uint32_t now)
{
    _act        = act;
    _act_at     = now;
    _message    = std::move(message);
    _message_at = now;
}

void AppPet::warmEgg(std::uint32_t now)
{
    using audio::EffectShape;
    if (_pet.warm(pet::secondsNow(0))) {
        sound(EffectShape::Triangle, 520.0F, 780.0F, 0.12F);
        sound(EffectShape::Triangle, 780.0F, 1040.0F, 0.2F, 0.12F);
        begin(Act::Hatch, "Hello!", now);
        _body.forgetSwings();
        save();
    } else {
        sound(EffectShape::Noise, 1800.0F, 900.0F, 0.06F);
        begin(Act::Refuse, "", now);
    }
}

void AppPet::move(std::uint32_t now)
{
    using audio::EffectShape;
    pet::Hand hand;
    if (_sensor.update()) {
        const auto& force = _sensor.sample().acceleration;
        hand.tilt         = _sensor.input().tiltX();
        hand.turn         = _sensor.input().turnRate();
        if (force.x != 0.0F || force.y != 0.0F || force.z != 0.0F) {
            hand.force = std::sqrt(force.x * force.x + force.y * force.y + force.z * force.z);
        }
    }
    const float seconds = static_cast<float>(std::min(now - _moved_at, std::uint32_t{100})) / 1000.0F;
    _moved_at           = now;
    const bool egg      = _pet.stage() == pet::Stage::Egg;
    _body.step(seconds, hand, !egg && !_pet.asleep());

    if (_body.takeCatch()) {
        sound(EffectShape::Sine, 420.0F, 760.0F, 0.12F);
    }
    if (_playing && !_body.playing()) {
        endGame(now);
    }
    const bool dizzy = _body.takeDizzy();
    const bool swing = _body.takeSwing();
    if (dizzy && !egg) {
        // Nobody sleeps through that.
        if (_pet.asleep()) {
            _pet.wake();
            save();
        }
        sound(EffectShape::Triangle, 900.0F, 260.0F, 0.5F);
        begin(Act::None, "Dizzy!", now);
    } else if (swing && egg) {
        warmEgg(now);
    } else if (swing && !_pet.asleep() && _act == Act::None && _body.swings() >= CradleSwings) {
        _body.forgetSwings();
        if (_pet.rest() < WellRested) {
            sound(EffectShape::Sine, 660.0F, 520.0F, 0.25F);
            sound(EffectShape::Sine, 520.0F, 390.0F, 0.4F, 0.3F);
            _pet.sleep();
            begin(Act::None, "Good night", now);
            save();
        } else {
            begin(Act::None, "Not sleepy", now);
        }
    }
}

void AppPet::endGame(std::uint32_t now)
{
    _playing          = false;
    const int catches = _body.catches();
    _body.stopGame();
    _pet.enjoy(catches);
    sound(audio::EffectShape::Triangle, 520.0F, 780.0F, 0.12F);
    sound(audio::EffectShape::Triangle, 780.0F, 1040.0F, 0.2F, 0.12F);
    begin(Act::None, "Yay! " + std::to_string(catches) + (catches == 1 ? " catch" : " catches"), now);
    save();
}

void AppPet::press(std::uint32_t now)
{
    using audio::EffectShape;
    if (_pet.stage() == pet::Stage::Egg) {
        warmEgg(now);
        return;
    }
    if (_playing) {
        endGame(now);
        return;
    }
    // One thing at a time.
    if (_act == Act::Eat || _act == Act::Hatch || _body.dizzy()) {
        return;
    }
    if (_selected == 2) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _pet.asleep() ? _pet.wake() : _pet.sleep();
        _message.clear();
        save();
        return;
    }

    const bool feeding = _selected == 0;
    switch (feeding ? _pet.feed() : _pet.play()) {
        case pet::Reply::Done:
            if (feeding) {
                sound(EffectShape::Square, 300.0F, 220.0F, 0.06F, 0.45F);
                sound(EffectShape::Square, 320.0F, 230.0F, 0.06F, 0.70F);
                sound(EffectShape::Square, 340.0F, 240.0F, 0.06F, 0.95F);
            } else {
                sound(EffectShape::Sine, 420.0F, 760.0F, 0.16F);
                _body.startGame();
                _playing = true;
            }
            begin(feeding ? Act::Eat : Act::None, feeding ? "Yum!" : "", now);
            save();
            return;
        case pet::Reply::Enough:
            begin(Act::Refuse, feeding ? "Not hungry" : "Enough for now", now);
            break;
        case pet::Reply::TooTired:
            begin(Act::Refuse, "Too tired", now);
            break;
        case pet::Reply::TooHungry:
            begin(Act::Refuse, "Too hungry", now);
            break;
        case pet::Reply::Asleep:
            begin(Act::None, "Shh, asleep", now);
            break;
    }
    audio::play_ui_sfx(audio::UiSfx::Boundary);
}

pet::Pose AppPet::pose(std::uint32_t now) const
{
    const float seconds = static_cast<float>(now % 100000U) / 1000.0F;
    const float done    = static_cast<float>(now - _act_at) / static_cast<float>(ActMs);
    pet::Pose result;
    result.lean = _body.lean();
    if (_pet.stage() == pet::Stage::Egg) {
        if (_act == Act::Refuse && done < 0.45F) {
            result.sway = std::sin(done * 42.0F) * (1.0F - done / 0.45F);
        }
        return result;
    }

    const bool asleep = _pet.asleep();
    result.squash     = 0.025F * std::sin(seconds * (asleep ? 1.6F : 3.2F));
    result.sway       = std::sin(seconds * 1.3F) * 0.5F;
    result.eyesClosed = now % 3700U < 130U;
    result.stride     = std::abs(_body.speed()) > 8.0F ? _body.stride() : 0.0F;
    result.hop        = 0.12F * std::sin(_body.bump() * 3.1415927F);
    result.sway -= std::clamp(_body.speed() * 0.025F, -2.0F, 2.0F);
    result.mouthOpen = _playing;
    if (_body.dizzy()) {
        result.dizzy = true;
        result.lean  = std::sin(seconds * 7.0F) * 0.8F;
        result.sway  = std::sin(seconds * 7.0F + 1.0F) * 2.0F;
        return result;
    }
    switch (_act) {
        case Act::Eat:
            result.mouthOpen = done > 0.12F && done < 0.8F && std::fmod(done, 0.18F) < 0.09F;
            break;
        case Act::Hatch: {
            const float jump  = std::fmod(done * 3.0F, 1.0F);
            result.hop        = std::max(0.0F, 4.0F * jump * (1.0F - jump)) * 0.2F;
            result.squash     = jump < 0.12F || jump > 0.88F ? 0.1F : -0.04F;
            result.eyesClosed = false;
            result.mouthOpen  = true;
            break;
        }
        case Act::Refuse:
            result.sway = std::sin(done * 30.0F) * (1.0F - done) * 2.5F;
            break;
        case Act::None:
            break;
    }
    return result;
}

void AppPet::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    const int x = CenterX + static_cast<int>(std::lround(_body.x()));
    canvas.fillEllipse(x, GroundY + 1, 58, 8, Theme.track);
    pet::draw(canvas, _pet, x, GroundY, PetSize, pose(now));

    canvas.setBaseColor(Theme.background);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setTextColor(Theme.text);
    if (_pet.stage() == pet::Stage::Egg) {
        canvas.setFont(&TitleFont);
        canvas.drawString("A little egg", CenterX, 32);
        canvas.setFont(&TextFont);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("Rock it or press OK", CenterX, 208);
        return;
    }

    const float done = static_cast<float>(now - _act_at) / static_cast<float>(ActMs);
    if (_act == Act::Eat && done < 0.8F) {
        // Thrown to the mouth, then eaten in three bites.
        const float path = std::min(1.0F, done / 0.25F);
        const int berry  = x + 74 - static_cast<int>(74.0F * path);
        const int y      = 122 - static_cast<int>(std::sin(path * 3.14F) * 26.0F);
        const int radius = 9 - (done > 0.4F ? 3 : 0) - (done > 0.6F ? 3 : 0);
        gfx::fillSmoothCircle(canvas, berry, y, radius, BerryColor);
        gfx::fillSmoothCircle(canvas, berry + 1, y - radius, 2, 0x9CCB5E);
    } else if (_playing) {
        drawBall(CenterX + static_cast<int>(std::lround(_body.ball().x)));
    }
    if (_body.dizzy()) {
        drawStars(x, now);
    }
    if (_pet.asleep()) {
        for (int index = 0; index < 3; ++index) {
            const float rise =
                std::fmod(static_cast<float>(now % 90000U) / 3000.0F + static_cast<float>(index) / 3.0F, 1.0F);
            canvas.setFont(index == 0 ? &TitleFont : &TextFont);
            canvas.setTextColor(rise > 0.75F ? Theme.track : Theme.accent);
            canvas.drawString("z", x + 48 + static_cast<int>(rise * 26.0F), 112 - static_cast<int>(rise * 50.0F));
        }
    }

    canvas.setFont(&TextFont);
    canvas.setTextColor(Theme.text);
    std::string text = _message;
    if (_playing) {
        text = _body.catches() > 0 ? std::to_string(_body.catches()) : "Tilt to roll the ball";
    } else if (text.empty()) {
        text = "Day " + std::to_string(_pet.day()) + ", " + moodName(_pet.mood());
    }
    canvas.drawString(text.c_str(), CenterX, 176);
    drawMeters();
    drawButtons();
}

void AppPet::drawBall(int x) const
{
    auto& canvas      = GetHAL().gfxCanvas();
    const auto& ball  = _body.ball();
    const auto radius = static_cast<int>(pet::Body::BallRadius);
    const int y       = GroundY + 3 - radius - static_cast<int>(std::lround(ball.y));
    canvas.fillEllipse(x, GroundY + 4, std::max(4, radius - static_cast<int>(ball.y * 0.1F)), 3, Theme.track);
    gfx::fillSmoothCircle(canvas, x, y, radius, BallColor);
    // It turns while it rolls.
    gfx::fillSmoothCircle(canvas, x + static_cast<int>(std::lround(5.5F * std::sin(ball.rolled))),
                          y - static_cast<int>(std::lround(5.5F * std::cos(ball.rolled))), 3, 0xFFFFFF);
}

void AppPet::drawStars(int x, std::uint32_t now) const
{
    auto& canvas = GetHAL().gfxCanvas();
    for (int index = 0; index < 3; ++index) {
        const float angle = static_cast<float>(now % 60000U) * 0.006F + 2.0943951F * static_cast<float>(index);
        const float depth = std::sin(angle);
        gfx::fillSmoothCircle(canvas, x + static_cast<int>(std::lround(40.0F * std::cos(angle))),
                              76 + static_cast<int>(std::lround(8.0F * depth)), depth > 0.0F ? 5 : 3, StarColor);
    }
}

void AppPet::drawMeters() const
{
    auto& canvas                               = GetHAL().gfxCanvas();
    const std::pair<const char*, int> meters[] = {{"Food", _pet.food()}, {"Fun", _pet.fun()}, {"Rest", _pet.rest()}};
    int x                                      = ButtonX;
    canvas.setFont(&SmallFont);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    for (const auto& [name, value] : meters) {
        canvas.setBaseColor(Theme.background);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString(name, x + ButtonWidth / 2, 15);
        gfx::fillSmoothRoundRect(canvas, x, 27, ButtonWidth, 10, 5, Theme.track);
        if (value > 0) {
            gfx::fillSmoothRoundRect(canvas, x, 27, std::max(10, value * ButtonWidth / 100), 10, 5,
                                     value < 30 ? BerryColor : Theme.accent);
        }
        x += ButtonStep;
    }
}

void AppPet::drawButtons()
{
    auto& canvas                         = GetHAL().gfxCanvas();
    const char* const names[ButtonCount] = {"Feed", "Play", _pet.asleep() ? "Wake" : "Sleep"};
    canvas.setFont(&TextFont);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    const int selector = static_cast<int>(std::lround(_selector_x.directValue()));
    gfx::fillSmoothRoundRect(canvas, selector - 5, ButtonY - 5, ButtonWidth + 10, ButtonHeight + 10, 19, Theme.accent);
    canvas.setBaseColor(Theme.surface);
    canvas.setTextColor(Theme.text);
    for (int index = 0; index < ButtonCount; ++index) {
        const int x = ButtonX + index * ButtonStep;
        gfx::fillSmoothRoundRect(canvas, x, ButtonY, ButtonWidth, ButtonHeight, 14, Theme.surface);
        canvas.drawString(names[index], x + ButtonWidth / 2, ButtonY + ButtonHeight / 2);
    }
}
