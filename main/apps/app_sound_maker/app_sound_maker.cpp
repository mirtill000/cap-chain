/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sound_maker.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>
#include <vector>

using namespace sound_maker;
using motion_game::write;

namespace {

constexpr ::view::ListTheme Theme = {
    .background = 0xCFEBE4,
    .surface    = 0xF6FDFB,
    .text       = 0x1F5F5C,
    .secondary  = 0x558C87,
    .accent     = 0x5DB8A8,
    .track      = 0xACD9CF,
};
constexpr std::uint32_t WaveColor    = 0xF08A6C;
constexpr std::uint32_t WarningColor = 0xC65A3E;

constexpr char SavedKey[]         = "sounds";
constexpr std::uint32_t OkHeldMs  = 600;
constexpr std::uint32_t FrameMs   = 40;
constexpr std::uint32_t VolumeMs  = 2000;
constexpr std::uint32_t LevelMs   = 80;
constexpr int LevelStep           = 10;
constexpr int RepeatsBeforeFaster = 14;
constexpr int Middle              = 120;
constexpr int CardX               = 16;
constexpr int CardY               = 50;
constexpr int CardWidth           = 208;
constexpr int CardHeight          = 104;
// A tone that was forgotten.
constexpr std::uint32_t LongestTone       = 10 * 60;
constexpr std::array<int, 7> SleepMinutes = {0, 15, 30, 45, 60, 90, 480};

struct Description {
    const char* name;
    const char* about;
};
constexpr std::array<Description, static_cast<std::size_t>(Sound::Count)> Sounds = {{
    {"Tone", "20 to 18000 Hz"},
    {"Ultrasound", "18 to 22 kHz"},
    {"White noise", "Like a hiss"},
    {"Pink noise", "Softer, to focus"},
    {"Rain", "To sleep"},
    {"Waves", "To sleep"},
    {"Wind", "To sleep"},
    {"Fire", "To sleep"},
    {"Brown noise", "Deep, to sleep"},
    {"Sweep", "To try the speaker"},
}};
constexpr std::array<const char*, static_cast<std::size_t>(Shape::Count)> Shapes = {"Sine", "Triangle", "Square",
                                                                                    "Saw"};
constexpr std::array<const char*, static_cast<std::size_t>(Step::Count)> Steps   = {"Notes", "1 Hz", "10 Hz", "100 Hz"};
constexpr std::array<const char*, 12> NoteNames = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};

template <typename Value>
Value following(Value value)
{
    return static_cast<Value>((static_cast<int>(value) + 1) % static_cast<int>(Value::Count));
}

std::string noteName(float hertz)
{
    const int note = nearestNote(hertz);
    return NoteNames[static_cast<std::size_t>(note % 12)] + std::to_string(note / 12 - 1);
}

std::string timerText(int minutes)
{
    if (minutes == 0) {
        return "Never";
    }
    return minutes < 60 || minutes % 60 != 0 ? std::to_string(minutes) + " min" : std::to_string(minutes / 60) + " h";
}

}  // namespace

AppSoundMaker::AppSoundMaker() : _theme_color(Theme.background)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Sound Maker";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_sound_maker);
    app_info.userData = &_theme_color;
}

void AppSoundMaker::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppSoundMaker::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    load();
    _list  = std::make_unique<::view::ListView>(Theme);
    _synth = std::make_shared<Synth>(audio::UsualSampleRate, GetHAL().randomU32());
    show(Page::List);
}

void AppSoundMaker::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (_synth->playing()) {
        // In the dark too.
        power_save::keepRunning();
        // An alarm has changed it.
        audio::use_sample_rate(_synth->rate());
    }
    if (_page == Page::Player) {
        updatePlayer(now, event);
    } else if (_page == Page::Digits) {
        updateDigits(event);
    } else {
        updateList(now, event);
    }
}

void AppSoundMaker::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    audio::set_source(nullptr);
    audio::use_sample_rate(audio::UsualSampleRate);
    _synth.reset();
    _list.reset();
    save();
}

/* --------------------------------- Choices -------------------------------- */

void AppSoundMaker::load()
{
    Choices read;
    int shape      = 0;
    int step       = 0;
    int tone       = 0;
    int ultrasound = 0;
    _saved         = GetHAL().loadAppText(SavedKey);
    _choices       = {};
    // The tone in hundredths of hertz, for the notes.
    if (std::sscanf(_saved.c_str(), "%2d %2d %2d %8d %8d %3d %2d", &read.sound, &shape, &step, &tone, &ultrasound,
                    &read.level, &read.timer) != 7 ||
        read.sound < 0 || read.sound >= static_cast<int>(Sound::Count) || shape < 0 ||
        shape >= static_cast<int>(Shape::Count) || step < 0 || step >= static_cast<int>(Step::Count) ||
        read.level < LevelStep || read.level > 100 || read.timer < 0 ||
        read.timer >= static_cast<int>(SleepMinutes.size())) {
        return;
    }
    read.shape      = static_cast<Shape>(shape);
    read.step       = static_cast<Step>(step);
    read.tone       = std::clamp(static_cast<float>(tone) / 100.0F, ToneRange.lowest, ToneRange.highest);
    read.ultrasound = std::clamp(static_cast<float>(ultrasound), UltrasoundRange.lowest, UltrasoundRange.highest);
    _choices        = read;
}

void AppSoundMaker::save()
{
    char text[48] = {};
    std::snprintf(text, sizeof(text), "%d %d %d %d %d %d %d", _choices.sound, static_cast<int>(_choices.shape),
                  static_cast<int>(_choices.step), static_cast<int>(std::lround(_choices.tone * 100.0F)),
                  static_cast<int>(std::lround(_choices.ultrasound)), _choices.level, _choices.timer);
    if (text == _saved) {
        return;
    }
    _saved = text;
    if (!GetHAL().saveAppText(SavedKey, text)) {
        mclog::tagWarn(getAppInfo().name, "failed to save");
    }
}

/* ---------------------------------- Lists --------------------------------- */

void AppSoundMaker::show(Page page)
{
    _page  = page;
    _dirty = true;
    _ok_since.reset();
    if (page == Page::List) {
        std::vector<::view::ListRow> rows;
        for (const auto& sound : Sounds) {
            rows.push_back({sound.name, sound.about, -1});
        }
        _list->setHeader("Sound Maker", false);
        _list->setRows(std::move(rows));
        _list->select(static_cast<std::size_t>(_choices.sound));
    } else if (page == Page::Options) {
        fillOptions();
        _list->select(0);
    } else if (page == Page::Digits) {
        long value = std::lround(frequency());
        for (std::size_t index = _digits.size(); index-- > 0; value /= 10) {
            _digits[index] = static_cast<int>(value % 10);
        }
        _digit = 0;
        // The keys already make a sound.
        _synth->stop();
    }
    _list->redraw();
}

void AppSoundMaker::fillOptions()
{
    std::vector<::view::ListRow> rows;
    if (isTone(sound())) {
        rows.push_back({"Write the hertz", std::to_string(std::lround(frequency())) + " Hz", -1});
        rows.push_back({"Arrows change by", Steps[static_cast<std::size_t>(_choices.step)], -1});
        rows.push_back({"Volume", std::to_string(_choices.level) + "%", -1});
        if (sound() == Sound::Tone) {
            rows.push_back({"Shape", Shapes[static_cast<std::size_t>(_choices.shape)], -1});
        }
    } else {
        rows.push_back({"Stop after", timerText(SleepMinutes[static_cast<std::size_t>(_choices.timer)]), -1});
    }
    rows.push_back({"Done", "", -1});
    _list->setHeader(Sounds[static_cast<std::size_t>(_choices.sound)].name, false);
    _list->setRows(std::move(rows));
}

void AppSoundMaker::changeOption(std::size_t selected)
{
    if (!isTone(sound())) {
        if (selected != 0) {
            show(Page::Player);
            return;
        }
        _choices.timer = (_choices.timer + 1) % static_cast<int>(SleepMinutes.size());
        if (_synth->wanted()) {
            // It starts again from now.
            play();
        }
    } else if (selected == 0) {
        show(Page::Digits);
        return;
    } else if (selected == 1) {
        _choices.step = following(_choices.step);
    } else if (selected == 2) {
        _choices.level = _choices.level >= 100 ? LevelStep : _choices.level + LevelStep;
        _synth->setLevel(static_cast<float>(_choices.level) / 100.0F);
    } else if (selected == 3 && sound() == Sound::Tone) {
        _choices.shape = following(_choices.shape);
        _synth->setShape(_choices.shape);
    } else {
        show(Page::Player);
        return;
    }
    fillOptions();
}

/* --------------------------------- Digits --------------------------------- */

void AppSoundMaker::updateDigits(input::KeyEvent event)
{
    const int change = event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat           ? 1
                       : event == input::KeyEvent::Previous || event == input::KeyEvent::PreviousRepeat ? -1
                                                                                                        : 0;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_digit == 0) {
            show(Page::Options);
            return;
        }
        --_digit;
        _dirty = true;
    } else if (change != 0) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        // Tens of thousands: no more than two.
        const int count = _digit == 0 ? 3 : 10;
        _digits[_digit] = (_digits[_digit] + change + count) % count;
        _dirty          = true;
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (++_digit == _digits.size()) {
            frequency() = std::clamp(static_cast<float>(written()), range().lowest, range().highest);
            // The arrows would leave it at the first press.
            if (_choices.step == Step::Notes) {
                _choices.step = Step::One;
            }
            save();
            show(Page::Player);
            play();
            return;
        }
        _dirty = true;
    }
    if (_dirty) {
        _dirty = false;
        drawDigits();
        GetHAL().presentGfx();
    }
}

int AppSoundMaker::written() const
{
    int value = 0;
    for (const int digit : _digits) {
        value = value * 10 + digit;
    }
    return value;
}

void AppSoundMaker::drawDigits() const
{
    constexpr int Step  = 43;
    constexpr int First = Middle - 2 * Step;
    auto& canvas        = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    write(canvas, "How many hertz", Middle, 28, TitleFont, Theme.secondary, Theme.background);
    for (std::size_t index = 0; index < _digits.size(); ++index) {
        const int x         = First + Step * static_cast<int>(index);
        const bool selected = index == _digit;
        const auto color    = selected ? Theme.accent : Theme.surface;
        gfx::fillSmoothRoundRect(canvas, x - 19, 66, 38, 64, 16, color);
        const char text[2] = {static_cast<char>('0' + _digits[index]), 0};
        write(canvas, text, x, 98, ValueFont, selected ? 0xFFFFFFU : Theme.text, color);
    }
    const int value    = written();
    const bool allowed = value >= static_cast<int>(range().lowest) && value <= static_cast<int>(range().highest);
    const std::string limits =
        std::to_string(std::lround(range().lowest)) + " to " + std::to_string(std::lround(range().highest)) + " Hz";
    write(canvas, limits.c_str(), Middle, 158, SmallFont, allowed ? Theme.secondary : WarningColor, Theme.background);
    write(canvas, "Arrows change the digit", Middle, 192, SmallFont, Theme.secondary, Theme.background);
    write(canvas, _digit + 1 == _digits.size() ? "OK to play" : "OK for the next one", Middle, 216, SmallFont,
          Theme.text, Theme.background);
}

/* ---------------------------------- Input --------------------------------- */

void AppSoundMaker::updateList(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_page == Page::List) {
            close();
        } else {
            show(Page::Player);
        }
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_page == Page::Options) {
            changeOption(_list->selected());
            return;
        }
        _choices.sound = static_cast<int>(_list->selected());
        _levels.fill(0.0F);
        show(Page::Player);
        play();
        return;
    }
    _list->handleInput(event);
    _list->update(now);
}

/* --------------------------------- Player --------------------------------- */

void AppSoundMaker::play()
{
    const std::uint32_t rate = needsHighRate(sound()) ? HighRate : audio::UsualSampleRate;
    if (_synth->rate() != rate) {
        audio::set_source(nullptr);
        _synth = std::make_shared<Synth>(rate, GetHAL().randomU32());
    }
    if (!audio::use_sample_rate(rate)) {
        mclog::tagError(getAppInfo().name, "the sample rate did not change");
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    _synth->setSound(sound());
    _synth->setShape(_choices.shape);
    _synth->setFrequency(frequency());
    _synth->setLevel(static_cast<float>(_choices.level) / 100.0F);
    _synth->play(needsHighRate(sound())
                     ? LongestTone
                     : static_cast<std::uint32_t>(SleepMinutes[static_cast<std::size_t>(_choices.timer)]) * 60U);
    audio::set_source(_synth);
}

void AppSoundMaker::turn(int change, bool held)
{
    _repeats = held ? _repeats + 1 : 0;
    if (isTone(sound())) {
        const bool hertz = _choices.step != Step::Notes;
        const int times  = hertz && _repeats > RepeatsBeforeFaster ? 5 : 1;
        const float next = stepped(frequency(), _choices.step, change * times, range());
        if (next == frequency() && !held) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
        frequency() = next;
        _synth->setFrequency(next);
        if (_synth->wanted()) {
            // Not forgotten.
            _synth->play(LongestTone);
        }
    } else {
        const int next = std::clamp(_choices.level + change * LevelStep, LevelStep, 100);
        if (next == _choices.level && !held) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
        _choices.level = next;
        _volume_at     = GetHAL().millis();
        _synth->setLevel(static_cast<float>(next) / 100.0F);
    }
    _dirty = true;
}

void AppSoundMaker::updatePlayer(std::uint32_t now, input::KeyEvent event)
{
    switch (event) {
        case input::KeyEvent::Home:
            // Back to the list it stops: another sound is chosen there.
            audio::play_ui_sfx(audio::UiSfx::Back);
            _synth->stop();
            save();
            show(Page::List);
            return;
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            turn(event == input::KeyEvent::Next ? 1 : -1, false);
            break;
        case input::KeyEvent::PreviousRepeat:
        case input::KeyEvent::NextRepeat:
            turn(event == input::KeyEvent::NextRepeat ? 1 : -1, true);
            break;
        case input::KeyEvent::OkPressed:
            _ok_since = now;
            break;
        case input::KeyEvent::OkReleased:
            if (_ok_since) {
                _ok_since.reset();
                if (_synth->wanted()) {
                    _synth->stop();
                } else {
                    play();
                }
                _dirty = true;
            }
            break;
        default:
            break;
    }
    if (_ok_since && now - *_ok_since >= OkHeldMs) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        show(Page::Options);
        return;
    }
    const bool moving = _synth->playing();
    if (moving && now - _level_at >= LevelMs) {
        _level_at = now;
        std::rotate(_levels.begin(), _levels.begin() + 1, _levels.end());
        _levels.back() = _synth->takePeak();
    }
    const std::uint32_t left = _synth->secondsLeft();
    if (left != _shown_sec) {
        _shown_sec = left;
        _dirty     = true;
    }
    if (screen_off::isOff() || (!_dirty && !(moving && now - _drawn_at >= FrameMs))) {
        return;
    }
    // Once more after the end, to show that it is still.
    _dirty    = moving && !_synth->playing();
    _drawn_at = now;
    draw(now);
    GetHAL().presentGfx();
}

void AppSoundMaker::draw(std::uint32_t now) const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    write(canvas, Sounds[static_cast<std::size_t>(_choices.sound)].name, Middle, 26, TitleFont, Theme.secondary,
          Theme.background);
    gfx::fillSmoothRoundRect(canvas, CardX, CardY, CardWidth, CardHeight, 24, Theme.surface);
    if (needsHighRate(sound())) {
        drawTone(now);
    } else {
        drawLevels();
    }

    const bool wanted = _synth->wanted();
    std::string state = "Volume " + std::to_string(_choices.level) + "%";
    if (GetHAL().getSpeakerVolume() <= 0) {
        state = "The volume is off in Settings";
    } else if (const std::uint32_t left = _synth->secondsLeft();
               wanted && left > 0 && !needsHighRate(sound()) && now - _volume_at >= VolumeMs) {
        char text[24] = {};
        std::snprintf(text, sizeof(text), "Stops in %u:%02u", static_cast<unsigned>(left / 60U),
                      static_cast<unsigned>(left % 60U));
        state = text;
    }
    if (sound() == Sound::Ultrasound && GetHAL().getSpeakerVolume() > 0) {
        state = "You may not hear it, pets can";
    }
    write(canvas, state.c_str(), Middle, 172, SmallFont, Theme.text, Theme.background);
    write(canvas, wanted ? "OK to stop, hold for more" : "OK to play, hold for more", Middle, 198, SmallFont,
          Theme.secondary, Theme.background);
    write(canvas, isTone(sound()) ? "Arrows change the hertz" : "Arrows change the volume", Middle, 220, SmallFont,
          Theme.secondary, Theme.background);
}

void AppSoundMaker::drawTone(std::uint32_t now) const
{
    auto& canvas      = GetHAL().gfxCanvas();
    const float hertz = isTone(sound()) ? frequency() : _synth->currentFrequency();
    std::string text  = std::to_string(std::lround(hertz)) + " Hz";
    write(canvas, text.c_str(), Middle, CardY + 28, ValueFont, Theme.text, Theme.surface);

    // More waves for a higher tone, as much as can be seen.
    constexpr int Left  = CardX + 18;
    constexpr int Width = CardWidth - 36;
    constexpr int WaveY = CardY + 72;
    const bool playing  = _synth->wanted();
    const float height  = playing ? 7.0F + 12.0F * static_cast<float>(_choices.level) / 100.0F : 0.0F;
    const float cycles  = 1.5F + 0.9F * std::log2(hertz / ToneRange.lowest);
    const float shift   = static_cast<float>(now % 2000U) / 2000.0F * 2.0F;
    const auto shape    = sound() == Sound::Tone ? _choices.shape : Shape::Sine;
    const auto valueAt  = [&](int x) {
        const float turns = cycles * static_cast<float>(x) / static_cast<float>(Width) + shift;
        const float part  = turns - std::floor(turns);
        switch (shape) {
            case Shape::Triangle:
                return part < 0.5F ? 4.0F * part - 1.0F : 3.0F - 4.0F * part;
            case Shape::Square:
                return part < 0.5F ? 1.0F : -1.0F;
            case Shape::Saw:
                return 2.0F * part - 1.0F;
            default:
                return std::sin(6.2831853F * part);
        }
    };
    const auto color = playing ? WaveColor : Theme.track;
    int before       = WaveY - static_cast<int>(std::lround(valueAt(0) * height));
    for (int x = 1; x <= Width; ++x) {
        const int y   = WaveY - static_cast<int>(std::lround(valueAt(x) * height));
        const int top = std::min(before, y);
        canvas.fillRect(Left + x - 1, top - 1, 3, std::abs(y - before) + 3, color);
        before = y;
    }
    if (sound() == Sound::Tone) {
        write(canvas, noteName(hertz).c_str(), CardX + CardWidth - 16, CardY + 14, SmallFont, Theme.secondary,
              Theme.surface, lgfx::textdatum_t::middle_right);
    }
}

void AppSoundMaker::drawLevels() const
{
    constexpr int Bar  = 8;
    auto& canvas       = GetHAL().gfxCanvas();
    const bool playing = _synth->playing();
    for (std::size_t index = 0; index < _levels.size(); ++index) {
        const float level = std::sqrt(_levels[index]);
        const int height  = playing ? std::max(Bar, static_cast<int>(std::lround(level * 78.0F))) : Bar;
        const int x       = CardX + 13 + Bar * static_cast<int>(index);
        gfx::fillSmoothRoundRect(canvas, x, CardY + CardHeight / 2 - height / 2, Bar - 2, height, (Bar - 2) / 2,
                                 playing ? WaveColor : Theme.track);
    }
}
