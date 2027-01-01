/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "name_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <array>
#include <assets/assets.h>
#include <cctype>
#include <cmath>
#include <hal/hal.h>
#include <string_view>
#include <utility>

namespace {

constexpr std::string_view Characters = "abcdefghijklmnopqrstuvwxyz 0123456789+-./";
struct CharacterSet {
    const char* label;
    std::string_view characters;
};

// All printable ASCII characters.
constexpr std::array<CharacterSet, 4> PasswordSets = {{
    {"abc", "abcdefghijklmnopqrstuvwxyz"},
    {"ABC", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"},
    {"123", "0123456789"},
    {"#+=", ".-_!@#$%&*+=?/,:;'\"()<>[]{}^~`|\\ "},
}};
constexpr std::uint32_t HoldMs                     = 500;

constexpr int DoneIndex      = 0;
constexpr int DeleteIndex    = 1;
constexpr int FirstCharacter = 2;

constexpr int CenterX     = 120;
constexpr int FieldY      = 42;
constexpr int FieldHeight = 56;
constexpr int WheelY      = 164;
constexpr int HintY       = 221;
constexpr int WheelPitch  = 62;
constexpr int BoxWidth    = 88;
constexpr int BoxHeight   = 64;

const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont NameFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_32};

}  // namespace

namespace view {

NameView::NameView(const ListTheme& theme, std::string title, std::size_t maximumSize, std::string name)
    : _theme(theme), _title(std::move(title)), _maximum_size(maximumSize), _name(std::move(name))
{
    auto& options          = _wheel.springOptions();
    options.visualDuration = 0.22F;
    options.bounce         = 0.15F;
    _position              = _name.empty() ? FirstCharacter : DoneIndex;
    _wheel.teleport(static_cast<float>(_position));
}

NameView NameView::password(const ListTheme& theme, std::string title, std::size_t minimumSize, std::size_t maximumSize)
{
    NameView view(theme, std::move(title), maximumSize);
    view._password     = true;
    view._minimum_size = minimumSize;
    return view;
}

std::string_view NameView::characters() const
{
    return _password ? PasswordSets[_set].characters : Characters;
}

int NameView::wrap(int position) const
{
    const int size = FirstCharacter + static_cast<int>(characters().size());
    return ((position % size) + size) % size;
}

void NameView::changeSet()
{
    const int index = wrap(_position);
    _set            = (_set + 1) % PasswordSets.size();
    // The same letter, small or capital.
    _position = PasswordSets[_set].label == std::string_view("ABC") && index >= FirstCharacter ? index : FirstCharacter;
    _wheel.teleport(static_cast<float>(_position));
    audio::play_ui_sfx(audio::UiSfx::Navigate);
}

NameView::Result NameView::handleInput(input::KeyEvent event)
{
    using input::KeyEvent;
    if (event == KeyEvent::Previous || event == KeyEvent::PreviousRepeat || event == KeyEvent::Next ||
        event == KeyEvent::NextRepeat) {
        _position += event == KeyEvent::Next || event == KeyEvent::NextRepeat ? 1 : -1;
        _wheel.move(static_cast<float>(_position));
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _ok_held = false;
    } else if (_password && event == KeyEvent::OkPressed) {
        // Taken when the button is released, unless it is held.
        _ok_held = true;
    } else if (event == KeyEvent::OkPressed || (event == KeyEvent::OkReleased && std::exchange(_ok_held, false))) {
        const int index = wrap(_position);
        if (index == DoneIndex) {
            if (name().size() >= _minimum_size) {
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                return Result::Done;
            }
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        } else if (index == DeleteIndex) {
            audio::play_ui_sfx(_name.empty() ? audio::UiSfx::Boundary : audio::UiSfx::Confirm);
            if (!_name.empty()) {
                _name.pop_back();
            }
        } else {
            const std::string character = characters()[index - FirstCharacter] == ' ' ? " " : label(index);
            const bool accepted = _name.size() < _maximum_size && (_password || !(character == " " && startsWord()));
            audio::play_ui_sfx(accepted ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
            if (accepted) {
                _name += character;
            }
        }
    }
    _dirty = _dirty || event != KeyEvent::None;
    return Result::Editing;
}

std::string NameView::name() const
{
    // A trailing space is only useful while typing.
    return !_password && !_name.empty() && _name.back() == ' ' ? _name.substr(0, _name.size() - 1) : _name;
}

bool NameView::startsWord() const
{
    return _name.empty() || _name.back() == ' ';
}

std::string NameView::label(int index) const
{
    if (index == DoneIndex) {
        return "Done";
    }
    if (index == DeleteIndex) {
        return "Del";
    }
    const char character = characters()[static_cast<std::size_t>(index - FirstCharacter)];
    if (character == ' ') {
        return "Space";
    }
    return std::string(1, !_password && startsWord() ? static_cast<char>(std::toupper(character)) : character);
}

void NameView::update(std::uint32_t now)
{
    if (_ok_held && GetHAL().btnA.pressedFor(HoldMs)) {
        _ok_held = false;
        _dirty   = true;
        changeSet();
    }
    _wheel.update(static_cast<float>(now) / 1000.0F);
    const bool animating = !_wheel.done();
    if (animating || _dirty) {
        _dirty = animating;
        draw();
        getToastManager().draw(GetHAL().gfxCanvas(), _theme.background);
        GetHAL().presentGfx();
    }
}

std::string NameView::visibleName(lgfx::LGFX_Sprite& canvas, const void* font, int width) const
{
    const auto* gfx_font = static_cast<const lgfx::LVGLFont*>(font);
    if (canvas.textWidth(_name.c_str(), gfx_font) <= width) {
        return _name;
    }
    // The end, where the next character goes.
    std::size_t start = 1;
    while (start < _name.size() && canvas.textWidth(("..." + _name.substr(start)).c_str(), gfx_font) > width) {
        ++start;
    }
    return "..." + _name.substr(start);
}

void NameView::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(_theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(_theme.secondary);
    canvas.setBaseColor(_theme.background);
    if (_password) {
        const std::string size = std::to_string(_name.size());
        canvas.drawString(fitText(canvas, &TitleFont, _title, 160).c_str(), 20, 24);
        canvas.setTextDatum(lgfx::textdatum_t::middle_right);
        canvas.drawString(size.c_str(), 220, 24);
        const std::string hint =
            _name.size() < _minimum_size && wrap(_position) == DoneIndex
                ? "At least " + std::to_string(_minimum_size) + " characters"
                : std::string("Hold OK for ") + PasswordSets[(_set + 1) % PasswordSets.size()].label;
        canvas.setTextDatum(lgfx::textdatum_t::middle_center);
        canvas.drawString(hint.c_str(), CenterX, HintY);
    } else {
        canvas.drawString(_title.c_str(), 20, 24);
    }

    gfx::fillSmoothRoundRect(canvas, 11, FieldY, 218, FieldHeight, 16, _theme.surface);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setTextColor(_theme.text);
    canvas.setBaseColor(_theme.surface);
    const auto* font       = canvas.textWidth(_name.c_str(), &NameFont) <= 190 ? &NameFont : &SmallFont;
    const std::string name = visibleName(canvas, font, 190);
    canvas.setFont(font);
    canvas.drawString(name.c_str(), CenterX, FieldY + FieldHeight / 2 - 1);
    const int cursor_x = CenterX + canvas.textWidth(name.c_str(), font) / 2 + 3;
    gfx::fillSmoothRoundRect(canvas, cursor_x, FieldY + 16, 3, FieldHeight - 32, 1, _theme.accent);

    gfx::fillSmoothRoundRect(canvas, CenterX - BoxWidth / 2 - 4, WheelY - BoxHeight / 2 - 4, BoxWidth + 8,
                             BoxHeight + 8, 22, _theme.accent);
    gfx::fillSmoothRoundRect(canvas, CenterX - BoxWidth / 2, WheelY - BoxHeight / 2, BoxWidth, BoxHeight, 18,
                             _theme.surface);

    const float wheel = _wheel.directValue();
    const int nearest = static_cast<int>(std::lround(wheel));
    for (int position = nearest - 2; position <= nearest + 2; ++position) {
        const float offset     = static_cast<float>(position) - wheel;
        const bool inside      = std::abs(offset) < 0.5F;
        const std::string text = label(wrap(position));
        // Outside the box the neighbours keep a constant distance from its border.
        const float spread =
            inside ? offset * WheelPitch
                   : offset * WheelPitch + std::copysign(static_cast<float>(BoxWidth - WheelPitch) / 2.0F, offset);
        const int x = CenterX + static_cast<int>(std::lround(spread));
        canvas.setFont(inside && text.size() == 1 ? &LargeFont : (inside ? &SmallFont : &TitleFont));
        canvas.setTextColor(inside ? _theme.text : _theme.secondary);
        canvas.setBaseColor(inside ? _theme.surface : _theme.background);
        if (inside) {
            canvas.setClipRect(CenterX - BoxWidth / 2, WheelY - BoxHeight / 2, BoxWidth, BoxHeight);
        }
        canvas.drawString(text.c_str(), x, WheelY - 1);
        canvas.clearClipRect();
    }
}

}  // namespace view
