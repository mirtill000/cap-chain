/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "visit_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/app_pet/pet_clock.h>
#include <apps/app_pet/pet_draw.h>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using audio::EffectShape;
using motion_game::write;

namespace {

constexpr int Middle           = 120;
constexpr int GroundY          = 156;
constexpr int PetSize          = 66;
constexpr int ButtonCount      = 3;
constexpr int ButtonX          = 11;
constexpr int ButtonY          = 192;
constexpr int ButtonWidth      = 66;
constexpr int ButtonHeight     = 34;
constexpr int ButtonStep       = 76;
constexpr float WalkSeconds    = 1.1F;
constexpr float TreatSeconds   = 1.4F;
constexpr float BallSeconds    = 3.0F;
constexpr float MessageSeconds = 2.4F;
constexpr std::uint32_t LiveMs = 1000;

constexpr std::uint32_t Grass = 0xB9DDA6;
constexpr std::uint32_t Berry = 0xE8788A;
constexpr std::uint32_t Ball  = 0x7FA8E8;
constexpr std::uint32_t White = 0xFFFFFF;
constexpr std::uint32_t Skin  = 0xF2C98F;
constexpr std::uint32_t Shade = 0xA6CF92;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

void sound(EffectShape shape, float from, float to, float seconds, float delay = 0.0F)
{
    audio::play_effect({shape, from, to, seconds, 0.25F, delay});
}

}  // namespace

namespace pet_visit {

void VisitGame::Walk::step(float seconds)
{
    place = std::clamp(place + (here ? -seconds : seconds) / WalkSeconds, 0.0F, 1.0F);
}

void VisitGame::start(const duo::Round&, std::uint32_t now)
{
    pet::Pet own;
    own.load(GetHAL().loadAppText(pet::SavedKey));
    if (const std::int64_t clock = pet::secondsNow(-1); clock >= 0) {
        own.live(clock);
    }
    _visit.start(own);
    _loaded     = true;
    _own_walk   = {0.0F, true};
    _guest_walk = {};
    _live_at    = now;
}

void VisitGame::save()
{
    // Without a pet there is nothing to keep, and the egg of who only hosts stays as it was.
    if (_loaded && _visit.own().stage() != pet::Stage::Egg &&
        !GetHAL().saveAppText(pet::SavedKey, _visit.own().save())) {
        mclog::tagWarn("Pet Visit", "cannot save the pet");
    }
}

void VisitGame::alone()
{
    if (_loaded) {
        _visit.alone();
        save();
        _loaded = false;
    }
}

void VisitGame::say(std::string text)
{
    _message      = std::move(text);
    _message_left = MessageSeconds;
}

void VisitGame::live(std::uint32_t now)
{
    if (now - _live_at < LiveMs) {
        return;
    }
    _live_at = now;
    if (const std::int64_t clock = pet::secondsNow(-1); clock >= 0) {
        _visit.own().live(clock);
    }
}

void VisitGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _time += Seconds;
    _treat_left   = std::max(0.0F, _treat_left - Seconds);
    _ball_left    = std::max(0.0F, _ball_left - Seconds);
    _message_left = std::max(0.0F, _message_left - Seconds);
    live(controls.now);
    _own_walk.here   = !_visit.away();
    _guest_walk.here = _visit.guest().has_value();
    if (_visit.guest()) {
        _last_guest = *_visit.guest();
    }
    _own_walk.step(Seconds);
    _guest_walk.step(Seconds);

    if (controls.previous || controls.next) {
        _selected = (_selected + (controls.next ? 1 : ButtonCount - 1)) % ButtonCount;
        audio::play_ui_sfx(audio::UiSfx::Navigate);
    } else if (controls.ok) {
        press();
    }
    while (auto message = _visit.takeMessage()) {
        line.send(std::move(*message));
    }
    if (_visit.takeChanged()) {
        save();
    }
}

void VisitGame::press()
{
    Result result = Result::Done;
    if (_selected == 0) {
        result = _visit.treat();
        if (result == Result::Done) {
            _treat_left = TreatSeconds;
            say("Yum!");
            for (int bite = 0; bite < 3; ++bite) {
                sound(EffectShape::Square, 300.0F + 20.0F * static_cast<float>(bite), 220.0F, 0.06F,
                      0.45F + 0.25F * static_cast<float>(bite));
            }
        }
    } else if (_selected == 1) {
        result = _visit.ball();
        if (result == Result::Done) {
            _ball_left = BallSeconds;
            say(!_visit.away() && _visit.guest() ? "Together!" : "Catch!");
            sound(EffectShape::Sine, 420.0F, 760.0F, 0.16F);
        }
    } else if (_visit.away()) {
        result = _visit.call();
        say("Come home!");
        sound(EffectShape::Triangle, 660.0F, 990.0F, 0.2F);
    } else {
        result = _visit.send();
        if (result == Result::Done) {
            say("Have fun!");
            sound(EffectShape::Triangle, 784.0F, 523.0F, 0.25F);
        }
    }
    switch (result) {
        case Result::Done:
            return;
        case Result::Nobody:
            say("Nobody is here");
            break;
        case Result::StillAnEgg:
            say("Hatch the egg in Pet");
            break;
        case Result::Refused:
            say(_visit.own().asleep() && !_visit.away() && !_visit.guest() ? "Shh, asleep" : "Not now");
            break;
    }
    audio::play_ui_sfx(audio::UiSfx::Boundary);
}

void VisitGame::receive(const duo::Message& message, duo::Line&)
{
    const auto events = _visit.receive(message);
    if ((events & GuestCame) != 0) {
        say("A guest!");
        sound(EffectShape::Triangle, 523.0F, 784.0F, 0.14F);
        sound(EffectShape::Triangle, 784.0F, 1047.0F, 0.2F, 0.14F);
        duo::feel::pulse(0.8F);
    }
    if ((events & GuestLeft) != 0) {
        say("Bye bye!");
        sound(EffectShape::Triangle, 784.0F, 523.0F, 0.25F);
    }
    if ((events & GotTreat) != 0) {
        say("It got a treat");
        sound(EffectShape::Sine, 660.0F, 880.0F, 0.12F);
        duo::feel::pulse(0.5F);
    }
    if ((events & GotBall) != 0) {
        say("It is playing");
        sound(EffectShape::Sine, 420.0F, 760.0F, 0.16F);
        duo::feel::pulse(0.5F);
    }
}

/* --------------------------------- Drawing -------------------------------- */

void VisitGame::drawPet(lgfx::LGFX_Sprite& canvas, const pet::Pet& pet, const Walk& walk, int side) const
{
    if (!walk.visible()) {
        return;
    }
    const bool walking = walk.place > 0.0F;
    const float eased  = walk.place * walk.place;
    const int x        = Middle + side * (46 + static_cast<int>(std::lround(eased * 120.0F)));
    pet::Pose pose;
    const float phase = _time + static_cast<float>(side);
    pose.squash       = 0.025F * std::sin(phase * 3.2F);
    pose.eyesClosed   = std::fmod(phase, 3.7F) < 0.13F;
    pose.lean         = static_cast<float>(-side) * 0.3F;
    pose.stride       = walking ? _time * 12.0F : 0.0F;
    if (_treat_left > 0.0F && !pet.asleep()) {
        pose.mouthOpen = std::fmod(_treat_left, 0.36F) < 0.18F;
    }
    if (_ball_left > 0.0F && !pet.asleep()) {
        pose.hop       = std::max(0.0F, std::sin(_time * 7.0F + static_cast<float>(side))) * 0.16F;
        pose.mouthOpen = true;
    }
    canvas.fillEllipse(x, GroundY + 1, 32, 6, Shade);
    pet::draw(canvas, pet, x, GroundY, PetSize, pose);
}

void VisitGame::draw(lgfx::LGFX_Sprite& canvas)
{
    const auto& own = _visit.own();
    canvas.fillScreen(Theme.background);
    canvas.fillEllipse(Middle, GroundY + 34, 150, 44, Grass);
    const char* title = "At home";
    if (_visit.away()) {
        title = _visit.guest() ? "They swapped homes" : "Your pet is away";
    } else if (_visit.guest()) {
        title = "You have a guest";
    }
    write(canvas, title, Middle, 22, HeaderFont, Theme.text, Theme.background);
    // How the own pet is, wherever it is.
    const std::pair<const char*, int> meters[] = {{"Food", own.food()}, {"Fun", own.fun()}, {"Rest", own.rest()}};
    if (own.stage() != pet::Stage::Egg) {
        int x = ButtonX + 8;
        for (const auto& [name, value] : meters) {
            gfx::fillSmoothRoundRect(canvas, x, 42, 50, 8, 4, Theme.surface);
            gfx::fillSmoothRoundRect(canvas, x, 42, std::max(8, value / 2), 8, 4, value < 30 ? Berry : Theme.accent);
            x += ButtonStep;
        }
    }

    drawPet(canvas, own, _own_walk, -1);
    drawPet(canvas, _last_guest, _guest_walk, 1);
    if (!_own_walk.visible() && !_guest_walk.visible()) {
        write(canvas, "zzz... quiet here", Middle, 112, SmallFont, Theme.secondary, Theme.background);
    }
    if (_treat_left > 0.4F) {
        const float fall = std::min(1.0F, (TreatSeconds - _treat_left) * 2.5F);
        for (const int side : {-1, 1}) {
            if (side < 0 ? _own_walk.visible() : _guest_walk.visible()) {
                gfx::fillSmoothCircle(canvas, Middle + side * 14, 74 + static_cast<int>(std::lround(fall * 56.0F)), 7,
                                      Berry);
            }
        }
    }
    if (_ball_left > 0.0F) {
        const float swing = std::sin(_time * 3.0F);
        const int x       = Middle + static_cast<int>(std::lround(swing * 30.0F));
        const int y       = GroundY - 9 - static_cast<int>(std::lround(std::abs(std::cos(_time * 3.0F)) * 46.0F));
        gfx::fillSmoothCircle(canvas, x, y, 10, Ball);
        gfx::fillSmoothCircle(canvas, x + 3, y - 3, 3, White);
    }
    if (_message_left > 0.0F) {
        const int width = 24 + canvas.textWidth(_message.c_str(), &SmallFont);
        gfx::fillSmoothRoundRect(canvas, Middle - width / 2, 54, width, 24, 12, Theme.surface);
        write(canvas, _message.c_str(), Middle, 66, SmallFont, Theme.text, Theme.surface);
    }

    const char* const names[ButtonCount] = {"Treat", "Ball", _visit.away() ? "Call" : "Send"};
    for (int index = 0; index < ButtonCount; ++index) {
        const int x = ButtonX + index * ButtonStep;
        if (index == _selected) {
            gfx::fillSmoothRoundRect(canvas, x - 5, ButtonY - 5, ButtonWidth + 10, ButtonHeight + 10, 19, Theme.text);
        }
        gfx::fillSmoothRoundRect(canvas, x, ButtonY, ButtonWidth, ButtonHeight, 14, Theme.surface);
        write(canvas, names[index], x + ButtonWidth / 2, ButtonY + ButtonHeight / 2, SmallFont, Theme.text,
              Theme.surface);
    }
}

void VisitGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    // From one device to the other.
    const float turn = std::fmod(seconds, 3.0F) / 3.0F;
    for (const int side : {-1, 1}) {
        const int x = Middle + side * 62;
        gfx::fillSmoothRoundRect(canvas, x - 44, 48, 88, 88, 20, Theme.text);
        gfx::fillSmoothRoundRect(canvas, x - 38, 54, 76, 76, 15, Theme.surface);
    }
    const float path = std::clamp(turn * 1.6F - 0.3F, 0.0F, 1.0F);
    const int x      = Middle - 62 + static_cast<int>(std::lround(path * 124.0F));
    const int y      = 100 - static_cast<int>(std::lround(std::sin(path * 3.1416F) * 34.0F));
    gfx::fillSmoothCircle(canvas, x, y, 19, Theme.text);
    gfx::fillSmoothCircle(canvas, x, y, 15, Skin);
    gfx::fillSmoothCircle(canvas, x - 5, y - 2, 3, Theme.text);
    gfx::fillSmoothCircle(canvas, x + 5, y - 2, 3, Theme.text);
}

}  // namespace pet_visit
