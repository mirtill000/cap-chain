/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "button_grid.h"

#include "theme.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int Left        = 11;
constexpr int Top         = 44;
constexpr int Bottom      = 229;
constexpr int TileWidth   = 103;
constexpr int Gap         = 12;
constexpr int Border      = 4;
constexpr int DotRadius   = 6;
constexpr int DotDistance = 9;

const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont LabelFont{&font_noto_sans_semibold_20};

}  // namespace

namespace universal {

ButtonGrid::ButtonGrid(std::string title, std::vector<GridButton> buttons, std::size_t selected)
    : _title(std::move(title)), _buttons(std::move(buttons)), _selected(selected)
{
    for (auto* animation : {&_x, &_y}) {
        animation->springOptions().visualDuration = 0.3F;
        animation->springOptions().bounce         = 0.2F;
    }
    const Place place = placeOf(_selected);
    _x.teleport(static_cast<float>(place.x));
    _y.teleport(static_cast<float>(place.y));
}

int ButtonGrid::tileHeight() const
{
    const int rows = static_cast<int>(_buttons.size() + 1) / 2;
    return (Bottom - Top - Gap * (rows - 1)) / rows;
}

ButtonGrid::Place ButtonGrid::placeOf(std::size_t index) const
{
    return {Left + static_cast<int>(index % 2) * (TileWidth + Gap),
            Top + static_cast<int>(index / 2) * (tileHeight() + Gap)};
}

void ButtonGrid::handleInput(input::KeyEvent event)
{
    using input::KeyEvent;
    const bool next = event == KeyEvent::Next || event == KeyEvent::NextRepeat;
    if (!next && event != KeyEvent::Previous && event != KeyEvent::PreviousRepeat) {
        return;
    }
    _selected         = (_selected + (next ? 1 : _buttons.size() - 1)) % _buttons.size();
    const Place place = placeOf(_selected);
    _x.move(static_cast<float>(place.x));
    _y.move(static_cast<float>(place.y));
    _dirty = true;
    audio::play_ui_sfx(audio::UiSfx::Navigate);
}

void ButtonGrid::update(std::uint32_t now)
{
    auto& toasts        = ::view::getToastManager();
    const bool toasting = toasts.update(now) || toasts.hasPending();
    _x.update(static_cast<float>(now) / 1000.0F);
    _y.update(static_cast<float>(now) / 1000.0F);
    const bool animating = toasting || !_x.done() || !_y.done();
    if (animating || _dirty) {
        _dirty = animating;
        draw();
        toasts.draw(GetHAL().gfxCanvas(), Theme.background);
        GetHAL().presentGfx();
    }
}

void ButtonGrid::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.secondary);
    canvas.setBaseColor(Theme.background);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.drawString(_title.c_str(), 20, 22);
    const std::size_t codes = _buttons[_selected].codes;
    canvas.setTextDatum(lgfx::textdatum_t::middle_right);
    canvas.drawString((std::to_string(codes) + (codes == 1 ? " code" : " codes")).c_str(), 220, 22);

    const int height = tileHeight();
    gfx::fillSmoothRoundRect(canvas, static_cast<int>(std::lround(_x.directValue())) - Border,
                             static_cast<int>(std::lround(_y.directValue())) - Border, TileWidth + Border * 2,
                             height + Border * 2, 18, Theme.accent);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&LabelFont);
    canvas.setBaseColor(Theme.surface);
    for (std::size_t index = 0; index < _buttons.size(); ++index) {
        const auto& button = _buttons[index];
        const Place place  = placeOf(index);
        const int y        = place.y + height / 2;
        int x              = place.x + TileWidth / 2;
        gfx::fillSmoothRoundRect(canvas, place.x, place.y, TileWidth, height, 14, Theme.surface);
        if (button.color != 0) {
            const int width = canvas.textWidth(button.label.c_str());
            x += DotDistance;
            gfx::fillSmoothCircle(canvas, x - width / 2 - DotRadius - 6, y - 1, DotRadius, button.color);
        }
        canvas.setTextColor(button.codes > 0 ? Theme.text : Theme.track);
        canvas.drawString(button.label.c_str(), x, y - 1);
    }
}

}  // namespace universal
