/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "synth.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>

// Plain tones, and endless noises to sleep or to work. They go on with the display off.
class AppSoundMaker : public mooncake::AppAbility {
public:
    AppSoundMaker();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        List,
        Player,
        Options,
        // The hertz, a digit at a time.
        Digits,
    };

    struct Choices {
        sound_maker::Shape shape = sound_maker::Shape::Sine;
        sound_maker::Step step   = sound_maker::Step::Notes;
        float tone               = 440.0F;
        float ultrasound         = 20000.0F;
        // Percent.
        int level = 50;
        // Of SleepMinutes, for the noises.
        int timer = 2;
        int sound = 0;
    };

    void load();
    void save();
    void show(Page page);
    void fillOptions();
    void changeOption(std::size_t selected);
    void updateDigits(input::KeyEvent event);
    void drawDigits() const;
    int written() const;
    void play();
    void updateList(std::uint32_t now, input::KeyEvent event);
    void updatePlayer(std::uint32_t now, input::KeyEvent event);
    void turn(int change, bool held);
    // The one of the tone or of the ultrasound.
    float& frequency()
    {
        return sound() == sound_maker::Sound::Ultrasound ? _choices.ultrasound : _choices.tone;
    }
    float frequency() const
    {
        return sound() == sound_maker::Sound::Ultrasound ? _choices.ultrasound : _choices.tone;
    }
    const sound_maker::Range& range() const
    {
        return sound() == sound_maker::Sound::Ultrasound ? sound_maker::UltrasoundRange : sound_maker::ToneRange;
    }
    sound_maker::Sound sound() const
    {
        return static_cast<sound_maker::Sound>(_choices.sound);
    }
    void draw(std::uint32_t now) const;
    void drawTone(std::uint32_t now) const;
    void drawLevels() const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    std::unique_ptr<::view::ListView> _list;
    std::shared_ptr<sound_maker::Synth> _synth;
    Choices _choices;
    std::string _saved;
    Page _page  = Page::List;
    bool _dirty = true;

    // OK acts when it goes up, because held it opens the options.
    std::optional<std::uint32_t> _ok_since;
    int _repeats = 0;
    std::array<int, 5> _digits{};
    std::size_t _digit = 0;
    // What was heard, the last on the right.
    std::array<float, 23> _levels{};
    std::uint32_t _level_at  = 0;
    std::uint32_t _drawn_at  = 0;
    std::uint32_t _shown_sec = 0;
    // The volume takes the place of the time for a moment.
    std::uint32_t _volume_at = 0;
};
