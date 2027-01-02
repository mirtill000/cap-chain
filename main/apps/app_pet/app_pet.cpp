/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_pet.h"

#include "pet_clock.h"
#include "pet_steps.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <cstddef>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using motion_game::drawDot;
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
constexpr int ButtonCount  = 4;
constexpr int ButtonX      = 4;
constexpr int ButtonY      = 194;
constexpr int ButtonWidth  = 55;
constexpr int ButtonHeight = 35;
constexpr int ButtonStep   = 59;
constexpr int MeterX       = 11;
constexpr int MeterWidth   = 66;
constexpr int MeterStep    = 76;
// The day, the steps and the stars take turns.
constexpr std::uint32_t StatusMs = 3500;
constexpr int CupStep            = 76;
constexpr int CupsY              = 150;
// Catches of the ball, and berries, for one star.
constexpr int StarCatches = 3;
constexpr int StarBerries = 3;

constexpr std::uint32_t BerryColor = 0xE8788A;
constexpr std::uint32_t BallColor  = 0x7FA8E8;
constexpr std::uint32_t StarColor  = 0xF2B544;
constexpr std::uint32_t ChiliColor = 0xD9483A;
constexpr std::uint32_t CupColor   = 0xE8A65A;
constexpr std::uint32_t CupEdge    = 0x9A6230;
constexpr std::uint32_t CupShade   = 0xF6CC8E;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

void sound(audio::EffectShape shape, float from, float to, float seconds, float delay = 0.0F)
{
    audio::play_effect({shape, from, to, seconds, 0.25F, delay});
}

// With a comma after the thousands.
std::string stepsText(int steps)
{
    std::string text = std::to_string(steps);
    if (text.size() > 3) {
        text.insert(text.size() - 3, ",");
    }
    return text + (steps == 1 ? " step today" : " steps today");
}

std::string starsText(int stars)
{
    return std::to_string(stars) + (stars == 1 ? " star" : " stars");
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
    _body = {};
    _game = Game::None;
    _page = Page::Room;
    _shop.reset();
    _sensor.start();
    _sensor.input().startCalibration();
    _moved_at = now;
    _lived_at = now - LiveMs;
    _drawn_at = now - FrameMs;
    pet::countSteps();
    grow(now);
}

// What was walked since the last time.
void AppPet::grow(std::uint32_t now)
{
    if (_pet.stage() == pet::Stage::Egg) {
        return;
    }
    const int days = pet::home().takeGrowth();
    if (days <= 0) {
        return;
    }
    const auto before = _pet.stage();
    _pet.grow(days);
    pet::saveHome();
    save();
    sound(audio::EffectShape::Triangle, 520.0F, 780.0F, 0.12F);
    sound(audio::EffectShape::Triangle, 780.0F, 1040.0F, 0.2F, 0.12F);
    begin(Act::Hatch, _pet.stage() != before ? "Look, I grew up!" : "Your steps: I grew!", now);
}

void AppPet::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    duo::feel::update(now);
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_game != Game::None) {
            endGame(now);
        } else if (_page != Page::Room) {
            showPage(Page::Room, _page == Page::Shop ? 3 : 1);
        } else {
            close();
            return;
        }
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

    if (_page == Page::Shop) {
        _moved_at = now;
        updateShop(now, event);
        return;
    }

    const bool egg = _pet.stage() == pet::Stage::Egg;
    if (event == input::KeyEvent::OkPressed) {
        press(now);
    } else if (_game != Game::None && (event == input::KeyEvent::Previous || event == input::KeyEvent::Next)) {
        if (_game == Game::Cups) {
            audio::play_ui_sfx(audio::UiSfx::Navigate);
            _cup = std::clamp(_cup + (event == input::KeyEvent::Next ? 1 : -1), 0, pet::Cups::Count - 1);
        }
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
    duo::feel::stop();
    if (_game != Game::None) {
        endGame(GetHAL().millis());
    }
    _shop.reset();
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
        // Its steps begin now.
        pet::countSteps();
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
    const bool ball     = _game == Game::Ball || _game == Game::None;
    _body.step(seconds, ball ? hand : pet::Hand{}, !egg && !_pet.asleep() && ball);
    if (!ball) {
        // Shaken or cradled, it only thinks of the game.
        _body.takeDizzy();
        _body.takeSwing();
        stepGame(seconds, hand.tilt, now);
        return;
    }

    if (_body.takeCatch()) {
        sound(EffectShape::Sine, 420.0F, 760.0F, 0.12F);
    }
    if (_game == Game::Ball && !_body.playing()) {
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

/* ---------------------------------- Games --------------------------------- */

void AppPet::showPage(Page page, int selected)
{
    _page     = page;
    _selected = selected;
    _selector_x.teleport(static_cast<float>(ButtonX + selected * ButtonStep));
    _shop.reset();
    if (page == Page::Shop) {
        _shop = std::make_unique<::view::ListView>(Theme);
        fillShop();
    }
}

void AppPet::startGame(Game game, std::uint32_t now)
{
    using audio::EffectShape;
    const auto reply = _pet.play();
    // One that has enough fun plays all the same, for the stars.
    if (reply != pet::Reply::Done && reply != pet::Reply::Enough) {
        // Cradled, it may have fallen asleep on this page.
        const bool asleep = reply == pet::Reply::Asleep;
        begin(asleep ? Act::None : Act::Refuse,
              asleep ? "Shh, asleep" : (reply == pet::Reply::TooTired ? "Too tired" : "Too hungry"), now);
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    sound(EffectShape::Sine, 420.0F, 760.0F, 0.16F);
    _game = game;
    if (game == Game::Ball) {
        _body.startGame();
    } else if (game == Game::Berries) {
        _berries.start(GetHAL().randomU32());
    } else {
        _cups.start(GetHAL().randomU32());
        _cup = 1;
    }
    begin(Act::None, "", now);
    save();
}

void AppPet::stepGame(float seconds, float tilt, std::uint32_t now)
{
    using audio::EffectShape;
    if (_game == Game::Berries) {
        const auto events = _berries.step(seconds, tilt);
        if ((events & pet::Berries::Eaten) != 0) {
            sound(EffectShape::Square, 340.0F, 240.0F, 0.06F);
            sound(EffectShape::Sine, 620.0F, 880.0F, 0.1F, 0.04F);
        }
        if ((events & pet::Berries::Burnt) != 0) {
            duo::feel::pulse(0.4F);
            sound(EffectShape::Triangle, 900.0F, 260.0F, 0.4F);
        }
        if (!_berries.playing()) {
            endGame(now);
        }
        return;
    }
    const auto before = _cups.phase();
    if (_cups.step(seconds) && _cups.phase() == pet::Cups::Phase::Mix) {
        sound(EffectShape::Noise, 1500.0F, 900.0F, 0.05F);
    }
    if (_cups.phase() == pet::Cups::Phase::Choose && before == pet::Cups::Phase::Mix) {
        _cup = 1;
    } else if (_cups.phase() == pet::Cups::Phase::Over) {
        endGame(now);
    }
}

void AppPet::chooseCup(int place)
{
    if (!_cups.choose(place)) {
        return;
    }
    _cup = place;
    if (_cups.right()) {
        sound(audio::EffectShape::Triangle, 520.0F, 780.0F, 0.12F);
        sound(audio::EffectShape::Triangle, 780.0F, 1040.0F, 0.2F, 0.12F);
    } else {
        sound(audio::EffectShape::Triangle, 420.0F, 260.0F, 0.25F);
    }
}

void AppPet::endGame(std::uint32_t now)
{
    int count        = 0;
    int stars        = 0;
    const char* what = "";
    switch (std::exchange(_game, Game::None)) {
        case Game::Ball:
            count = _body.catches();
            stars = count / StarCatches;
            what  = count == 1 ? " catch" : " catches";
            _body.stopGame();
            _pet.enjoy(count);
            break;
        case Game::Berries:
            count = _berries.eaten();
            stars = count / StarBerries;
            what  = count == 1 ? " berry" : " berries";
            _berries.stop();
            _pet.enjoy(count / 2);
            break;
        case Game::Cups:
            count = _cups.found();
            stars = count;
            what  = " found";
            _cups.stop();
            _pet.enjoy(count * 2);
            break;
        case Game::None:
            return;
    }
    const int given = pet::home().win(stars, pet::today());
    if (given > 0) {
        pet::saveHome();
    }
    sound(audio::EffectShape::Triangle, 520.0F, 780.0F, 0.12F);
    sound(audio::EffectShape::Triangle, 780.0F, 1040.0F, 0.2F, 0.12F);
    begin(Act::None, std::to_string(count) + what + (given > 0 ? ", +" + starsText(given) : ""), now);
    save();
}

/* ---------------------------------- Shop ---------------------------------- */

void AppPet::fillShop()
{
    const auto& home = pet::home();
    std::vector<::view::ListRow> rows;
    for (std::size_t index = 0; index < pet::ThingCount; ++index) {
        const auto thing = static_cast<pet::Thing>(index);
        const auto& info = pet::infoOf(thing);
        std::string text = starsText(info.price);
        if (has(home.used(), thing)) {
            text = pet::isWorn(thing) ? "Worn, OK to take off" : "In the room, OK to put away";
        } else if (has(home.owned(), thing)) {
            text = pet::isWorn(thing) ? "Yours, OK to wear" : "Yours, OK to put here";
        } else if (home.stars() < info.price) {
            text += ", " + std::to_string(info.price - home.stars()) + " to go";
        }
        rows.push_back({info.name, std::move(text), -1});
    }
    _shop->setHeader("Shop, " + starsText(home.stars()), false);
    _shop->setRows(std::move(rows));
}

void AppPet::updateShop(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::OkPressed) {
        auto& home       = pet::home();
        const auto thing = static_cast<pet::Thing>(_shop->selected());
        if (has(home.owned(), thing)) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            home.use(thing, !has(home.used(), thing));
            pet::saveHome();
        } else if (home.buy(thing)) {
            sound(audio::EffectShape::Sine, 1047.0F, 1047.0F, 0.08F);
            sound(audio::EffectShape::Sine, 1319.0F, 1319.0F, 0.25F, 0.08F);
            pet::saveHome();
        } else {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
        fillShop();
    } else {
        _shop->handleInput(event);
    }
    _shop->update(now);
}

void AppPet::press(std::uint32_t now)
{
    using audio::EffectShape;
    if (_pet.stage() == pet::Stage::Egg) {
        warmEgg(now);
        return;
    }
    if (_game == Game::Cups) {
        chooseCup(_cup);
        return;
    }
    if (_game != Game::None) {
        endGame(now);
        return;
    }
    // One thing at a time.
    if (_act == Act::Eat || _act == Act::Hatch || _body.dizzy()) {
        return;
    }
    if (_page == Page::Games) {
        if (_selected == 3) {
            audio::play_ui_sfx(audio::UiSfx::Back);
            showPage(Page::Room, 1);
        } else {
            startGame(static_cast<Game>(_selected + 1), now);
        }
        return;
    }
    if (_selected == 3) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        showPage(Page::Shop);
        return;
    }
    if (_selected == 1 && !_pet.asleep()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        showPage(Page::Games);
        return;
    }
    if (_selected == 2) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _pet.asleep() ? _pet.wake() : _pet.sleep();
        _message.clear();
        save();
        return;
    }

    // Only a sleeping one comes here with Play.
    switch (_selected == 1 ? pet::Reply::Asleep : _pet.feed()) {
        case pet::Reply::Done:
            sound(EffectShape::Square, 300.0F, 220.0F, 0.06F, 0.45F);
            sound(EffectShape::Square, 320.0F, 230.0F, 0.06F, 0.70F);
            sound(EffectShape::Square, 340.0F, 240.0F, 0.06F, 0.95F);
            begin(Act::Eat, "Yum!", now);
            save();
            return;
        case pet::Reply::Asleep:
            begin(Act::None, "Shh, asleep", now);
            break;
        default:
            begin(Act::Refuse, "Not hungry", now);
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
    result.mouthOpen = _game == Game::Ball || _game == Game::Berries;
    if (_game == Game::Berries) {
        result.stride = std::abs(_berries.speed()) > 12.0F ? _berries.stride() : 0.0F;
        result.lean   = std::clamp(_berries.speed() / 190.0F, -1.0F, 1.0F);
        result.dizzy  = _berries.burning();
        return result;
    }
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
    if (_game == Game::Cups) {
        drawCups();
        return;
    }
    const auto& home = pet::home();
    const float from = _game == Game::Berries ? _berries.x() : _body.x();
    const int x      = CenterX + static_cast<int>(std::lround(from));
    if (_pet.stage() != pet::Stage::Egg && _game == Game::None) {
        pet::drawRoom(canvas, home.used(), CenterX, GroundY, static_cast<float>(now % 1000000U) / 1000.0F);
    }
    if (_game != Game::None || !has(home.used(), pet::Thing::Rug)) {
        canvas.fillEllipse(x, GroundY + 1, 58, 8, Theme.track);
    }
    pet::draw(canvas, _pet, x, GroundY, PetSize, pose(now), home.used());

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
        gfx::fillSmoothCircle(canvas, berry + 1, y - radius, 2, 0x9CCB5EU);
    } else if (_game == Game::Berries) {
        drawBerries();
    } else if (_game == Game::Ball) {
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
    canvas.drawString(status(now).c_str(), CenterX, 176);
    if (_game == Game::Berries) {
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("Tilt to run", CenterX, 208);
        return;
    }
    drawMeters();
    drawButtons();
}

std::string AppPet::status(std::uint32_t now) const
{
    if (_game == Game::Ball) {
        return _body.catches() > 0 ? std::to_string(_body.catches()) : "Tilt to roll the ball";
    }
    if (_game == Game::Berries) {
        return std::to_string(_berries.eaten()) + (_berries.eaten() == 1 ? " berry, " : " berries, ") +
               std::to_string(static_cast<int>(std::ceil(_berries.secondsLeft()))) + " s";
    }
    if (!_message.empty()) {
        return _message;
    }
    const auto& home = pet::home();
    switch (now / StatusMs % 4) {
        case 1:
            if (pet::stepsEnabled()) {
                return stepsText(home.stepsToday());
            }
            break;
        case 3:
            return starsText(home.stars());
        default:
            break;
    }
    return "Day " + std::to_string(_pet.day()) + ", " + moodName(_pet.mood());
}

void AppPet::drawBerries() const
{
    auto& canvas = GetHAL().gfxCanvas();
    for (const auto& item : _berries.items()) {
        if (!item.flying) {
            continue;
        }
        const float x = static_cast<float>(CenterX) + item.x;
        const float y = static_cast<float>(GroundY) - item.y;
        if (item.chili) {
            drawDot(canvas, x, y - 3.0F, 6.0F, ChiliColor);
            drawDot(canvas, x + 1.0F, y + 3.0F, 4.5F, ChiliColor);
            drawDot(canvas, x + 3.5F, y + 8.0F, 2.5F, ChiliColor);
            drawDot(canvas, x - 1.0F, y - 9.0F, 2.5F, 0x6FA24EU);
        } else {
            drawDot(canvas, x, y, 8.5F, BerryColor);
            drawDot(canvas, x + 1.0F, y - 8.0F, 2.5F, 0x9CCB5EU);
            drawDot(canvas, x - 3.0F, y - 2.5F, 2.0F, 0xF9C6CEU);
        }
    }
}

void AppPet::drawCups() const
{
    using Phase  = pet::Cups::Phase;
    auto& canvas = GetHAL().gfxCanvas();
    gfx::fillSmoothRoundRect(canvas, -4, CupsY - 8, 248, 26, 2, Theme.track);
    canvas.setBaseColor(Theme.background);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.text);
    const Phase phase = _cups.phase();
    const char* title = phase == Phase::Show     ? "Look at the berry"
                        : phase == Phase::Mix    ? "Follow it..."
                        : phase == Phase::Choose ? "Where is it?"
                        : _cups.right()          ? "Found!"
                                                 : "Not there";
    canvas.drawString(title, CenterX, 20);
    canvas.setFont(&TextFont);
    canvas.setTextColor(Theme.secondary);
    const std::string round =
        std::to_string(std::min(_cups.round() + 1, pet::Cups::Rounds)) + " of " + std::to_string(pet::Cups::Rounds);
    canvas.drawString((round + ", found " + std::to_string(_cups.found())).c_str(), CenterX, 216);

    const auto xOf = [this](int cup) {
        return static_cast<float>(CenterX) + (_cups.placeOf(cup) - 1.0F) * static_cast<float>(CupStep);
    };
    // What is behind first.
    for (const int layer : {-1, 0, 1}) {
        for (int cup = 0; cup < pet::Cups::Count; ++cup) {
            const float depth = _cups.depthOf(cup);
            if ((depth < -0.01F ? -1 : (depth > 0.01F ? 1 : 0)) != layer) {
                continue;
            }
            const int x    = static_cast<int>(std::lround(xOf(cup)));
            const int base = CupsY + static_cast<int>(std::lround(depth * 9.0F));
            const int y    = base - static_cast<int>(std::lround(_cups.liftOf(cup) * 40.0F));
            canvas.fillEllipse(x, base + 2, 30, 6, 0xC9B592U);
            if (cup == _cups.berry() && _cups.liftOf(cup) > 0.0F) {
                gfx::fillSmoothCircle(canvas, x, base - 9, 11, BerryColor);
                gfx::fillSmoothCircle(canvas, x + 1, base - 20, 3, 0x9CCB5EU);
            }
            gfx::drawWedgeLine(canvas, x, y - 48, x, y - 26, 20, 26, CupEdge);
            gfx::fillSmoothRoundRect(canvas, x - 30, y - 12, 60, 14, 5, CupEdge);
            gfx::drawWedgeLine(canvas, x, y - 48, x, y - 26, 17, 23, CupColor);
            canvas.fillRect(x - 25, y - 15, 51, 6, CupColor);
            gfx::drawWedgeLine(canvas, x - 9, y - 50, x - 13, y - 20, 2, 3, CupShade);
            gfx::fillSmoothRoundRect(canvas, x - 27, y - 7, 54, 6, 3, CupShade);
        }
    }
    if (phase == Phase::Choose) {
        const int x = CenterX + (_cup - 1) * CupStep;
        canvas.fillTriangle(x - 9, CupsY + 36, x + 9, CupsY + 36, x, CupsY + 24, Theme.accent);
    }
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
    int x                                      = MeterX;
    canvas.setFont(&SmallFont);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    for (const auto& [name, value] : meters) {
        canvas.setBaseColor(Theme.background);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString(name, x + MeterWidth / 2, 15);
        gfx::fillSmoothRoundRect(canvas, x, 27, MeterWidth, 10, 5, Theme.track);
        if (value > 0) {
            gfx::fillSmoothRoundRect(canvas, x, 27, std::max(10, value * MeterWidth / 100), 10, 5,
                                     value < 30 ? BerryColor : Theme.accent);
        }
        x += MeterStep;
    }
}

void AppPet::drawButtons()
{
    auto& canvas                         = GetHAL().gfxCanvas();
    const char* const names[ButtonCount] = {"Feed", "Play", _pet.asleep() ? "Wake" : "Sleep", "Shop"};
    const char* const games[ButtonCount] = {"Ball", "Berries", "Cups", "Back"};
    canvas.setFont(&SmallFont);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    const int selector = static_cast<int>(std::lround(_selector_x.directValue()));
    gfx::fillSmoothRoundRect(canvas, selector - 4, ButtonY - 4, ButtonWidth + 8, ButtonHeight + 8, 18, Theme.accent);
    canvas.setBaseColor(Theme.surface);
    canvas.setTextColor(Theme.text);
    for (int index = 0; index < ButtonCount; ++index) {
        const int x = ButtonX + index * ButtonStep;
        gfx::fillSmoothRoundRect(canvas, x, ButtonY, ButtonWidth, ButtonHeight, 14, Theme.surface);
        canvas.drawString((_page == Page::Games ? games : names)[index], x + ButtonWidth / 2,
                          ButtonY + ButtonHeight / 2);
    }
}
