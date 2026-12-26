/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "dashboard.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/app_pet/pet_clock.h>
#include <apps/app_pet/pet_draw.h>
#include <apps/app_weather/weather_view.h>
#include <apps/common/audio/audio.h>
#include <apps/common/list_view/list_view.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>

namespace {

constexpr int ScreenSize = 240;

// The clock is as wide as the two tiles.
constexpr int Margin      = 16;
constexpr int ClockY      = 34;
constexpr int ClockHeight = 72;
constexpr int TileY       = 118;
constexpr int TileWidth   = 98;
constexpr int TileHeight  = 72;
constexpr int TileRadius  = 22;
constexpr int PetX        = ScreenSize - Margin - TileWidth;

constexpr int SelectorPadding = 6;

// The same bar of the launcher.
constexpr int PanelX      = -7;
constexpr int PanelY      = 203;
constexpr int PanelWidth  = 254;
constexpr int PanelHeight = 45;
constexpr int PanelRadius = 23;

constexpr std::uint32_t BackgroundColor = 0xCBDEEE;
constexpr std::uint32_t SelectorColor   = 0x899BB9;
constexpr std::uint32_t PanelColor      = 0x6C7FA2;
constexpr std::uint32_t TileColor       = 0xF4F4F5;
constexpr std::uint32_t TextColor       = 0x4A5A78;
constexpr std::uint32_t SecondaryColor  = 0x7C8FAE;
constexpr std::uint32_t StatusColor     = 0x63717D;

constexpr std::uint32_t WeatherColor = weather::Theme.background;
constexpr std::uint32_t PetColor     = 0xEEE4D2;

constexpr std::uint32_t RefreshMs = 1000;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont ClockFont{&font_noto_sans_semibold_64};

constexpr const char* Weekdays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
constexpr const char* Months[]   = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

int roundToInt(float value)
{
    return static_cast<int>(std::lround(value));
}

void configure(uitk::AnimateValue& animation, float duration, float bounce)
{
    animation.springOptions().visualDuration = duration;
    animation.springOptions().bounce         = bounce;
}

void drawText(lgfx::LGFX_Sprite& canvas, const lgfx::LVGLFont& font, std::uint32_t color, std::uint32_t background,
              const std::string& text, int x, int y)
{
    canvas.setFont(&font);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text.c_str(), x, y);
}

std::string degrees(int value)
{
    return std::to_string(value) + "\xC2\xB0";
}

}  // namespace

namespace view {

DashboardView::Rectangle DashboardView::placeOf(Item item)
{
    if (item == Item::Menu) {
        // Behind the bar.
        return {static_cast<float>(PanelX), static_cast<float>(PanelY), static_cast<float>(PanelWidth),
                static_cast<float>(PanelHeight), static_cast<float>(PanelRadius)};
    }
    return {static_cast<float>((item == Item::Weather ? Margin : PetX) - SelectorPadding),
            static_cast<float>(TileY - SelectorPadding), static_cast<float>(TileWidth + SelectorPadding * 2),
            static_cast<float>(TileHeight + SelectorPadding * 2), static_cast<float>(TileRadius + SelectorPadding)};
}

void DashboardView::init(Item selected, std::optional<std::uint32_t> transitionColor)
{
    for (auto& value : _selector) {
        configure(value, 0.4F, 0.25F);
    }
    configure(_entrance, 0.5F, 0.25F);
    configure(_cover, 0.35F, 0.0F);
    // Both go from 0 to 1.
    for (auto* value : {&_entrance, &_cover}) {
        value->springOptions().restDelta = 0.002F;
        value->springOptions().restSpeed = 0.02F;
    }

    _selected             = selected;
    const auto rectangle  = placeOf(selected);
    const float values[4] = {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
    for (std::size_t index = 0; index < _selector.size(); ++index) {
        _selector[index].teleport(values[index]);
    }
    _covering    = transitionColor.has_value();
    _cover_color = transitionColor.value_or(0);
    _cover.teleport(_covering ? 1.0F : 0.0F);
    _cover.move(0.0F);
    _entrance.teleport(_covering ? 1.0F : 0.0F);
    _entrance.move(1.0F);
    _phase = Phase::Showing;

    auto& hal = GetHAL();
    weather::Place place;
    _has_place = weather::loadPlace(hal.loadAppText(weather::PlaceKey), place);
    weather::Forecast forecast;
    if (_has_place && weather::parseForecast(hal.loadAppText(weather::ForecastKey), forecast)) {
        _forecast = std::move(forecast);
    }
    _pet.load(hal.loadAppText(pet::SavedKey));
    _status_bar.create();
    refresh();
    _refreshed_at = hal.millis();
    _dirty        = true;
}

void DashboardView::select(Item item)
{
    _selected             = item;
    const auto rectangle  = placeOf(item);
    const float values[4] = {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
    for (std::size_t index = 0; index < _selector.size(); ++index) {
        _selector[index].move(values[index]);
    }
    _dirty = true;
}

void DashboardView::handleInput(input::KeyEvent event)
{
    if (_phase == Phase::Opening || _phase == Phase::Opened) {
        return;
    }
    constexpr int Count = 3;
    switch (event) {
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            audio::play_ui_sfx(audio::UiSfx::Navigate);
            select(static_cast<Item>((static_cast<int>(_selected) + (event == input::KeyEvent::Next ? 1 : Count - 1)) %
                                     Count));
            break;
        case input::KeyEvent::Home:
            if (_selected != Item::Menu) {
                audio::play_ui_sfx(audio::UiSfx::Navigate);
                select(Item::Menu);
            }
            break;
        case input::KeyEvent::OkPressed:
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _phase    = Phase::Opening;
            _covering = true;
            _cover_color =
                _selected == Item::Menu ? SelectorColor : (_selected == Item::Weather ? WeatherColor : PetColor);
            _cover.teleport(0.0F);
            _cover.move(1.0F);
            break;
        default:
            break;
    }
}

bool DashboardView::refresh()
{
    std::string time = "--:--";
    std::string half;
    std::string date;
    weather::Outlook outlook;
    DateTime now;
    if (GetHAL().getDateTime(now)) {
        const bool all_hours = GetHAL().deviceSettings().use24HourClock;
        const unsigned hour  = all_hours ? now.hour : (now.hour % 12U == 0 ? 12U : now.hour % 12U);
        char text[16]        = {};
        std::snprintf(text, sizeof(text), all_hours ? "%02u:%02u" : "%u:%02u", hour % 24U, now.minute % 60U);
        time = text;
        half = all_hours ? "" : (now.hour < 12 ? "AM" : "PM");
        date = std::string(Weekdays[now.weekday % 7U]) + " " + std::to_string(now.day) + " " +
               Months[(now.month + 11U) % 12U];
        const std::int64_t seconds = pet::secondsNow(0);
        _pet.live(seconds);
        if (_forecast) {
            outlook = weather::outlookAt(*_forecast, seconds / 60);
        }
    }
    const bool changed = time != _time || half != _half || date != _date || outlook.kind != _outlook.kind ||
                         outlook.maximum != _outlook.maximum || outlook.minimum != _outlook.minimum;
    _time    = std::move(time);
    _half    = std::move(half);
    _date    = std::move(date);
    _outlook = outlook;
    return changed;
}

void DashboardView::update(std::uint32_t now)
{
    if (_phase == Phase::Opened) {
        return;
    }
    if (now - _refreshed_at >= RefreshMs) {
        _refreshed_at = now;
        // The mood of the pet changes with the minutes.
        _dirty = refresh() || _dirty;
    }
    _dirty = _status_bar.update() || _dirty;

    const float seconds = static_cast<float>(now) / 1000.0F;
    for (auto* value : {&_selector[0], &_selector[1], &_selector[2], &_selector[3], &_entrance, &_cover}) {
        const bool moving = !value->done();
        value->update(seconds);
        _dirty = _dirty || moving;
    }
    if (_phase == Phase::Showing && _entrance.done() && _cover.done()) {
        _phase    = Phase::Ready;
        _covering = false;
        _dirty    = true;
    }
    if (_dirty) {
        _dirty = false;
        draw();
        GetHAL().presentGfx();
    }
    if (_phase == Phase::Opening && _cover.done()) {
        _phase = Phase::Opened;
        if (onOpen) {
            // The owner may delete this view.
            const auto open = onOpen;
            open(_selected);
        }
    }
}

void DashboardView::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(BackgroundColor);
    canvas.setTextSize(1);
    const float hidden = 1.0F - _entrance.directValue();
    // The lower ones come from farther away.
    drawClock(canvas, roundToInt(hidden * 120.0F));

    canvas.fillSmoothRoundRect(roundToInt(_selector[0].directValue()), roundToInt(_selector[1].directValue()),
                               std::max(2, roundToInt(_selector[2].directValue())),
                               std::max(2, roundToInt(_selector[3].directValue())),
                               _selected == Item::Menu ? PanelRadius : TileRadius + SelectorPadding,
                               _selected == Item::Menu && _selector[1].done() ? PanelColor : SelectorColor);
    drawWeather(canvas, roundToInt(hidden * 180.0F));
    drawPet(canvas, roundToInt(hidden * 220.0F));

    const int panel = PanelY + roundToInt(std::max(0.0F, hidden) * 40.0F);
    canvas.fillSmoothRoundRect(PanelX, panel, PanelWidth, PanelHeight, PanelRadius, PanelColor);
    canvas.setTextDatum(lgfx::textdatum_t::top_center);
    drawText(canvas, TitleFont, 0xFFFFFF, PanelColor,
             _selected == Item::Menu ? "Menu" : (_selected == Item::Weather ? "Weather" : "Pet"), ScreenSize / 2,
             panel + 11);

    // The date takes the place of the small time.
    _status_bar.draw(canvas);
    canvas.fillRect(60, 0, 120, 24, BackgroundColor);
    drawText(canvas, SmallFont, StatusColor, BackgroundColor, _date, ScreenSize / 2, 6);

    if (_covering) {
        const float grown     = std::clamp(_cover.directValue(), 0.0F, 1.0F);
        const auto start      = placeOf(_selected);
        const auto mix        = [grown](float from, float to) { return roundToInt(from + (to - from) * grown); };
        constexpr auto Screen = static_cast<float>(ScreenSize);
        if (grown > 0.01F) {
            canvas.fillSmoothRoundRect(mix(start.x, 0.0F), mix(start.y, 0.0F), mix(start.width, Screen),
                                       mix(start.height, Screen), std::max(1, mix(start.radius, 0.0F)), _cover_color);
        }
    }
}

void DashboardView::drawClock(lgfx::LGFX_Sprite& canvas, int shift) const
{
    const int y = ClockY + shift;
    canvas.fillSmoothRoundRect(Margin, y, ScreenSize - Margin * 2, ClockHeight, TileRadius, TileColor);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    drawText(canvas, ClockFont, TextColor, TileColor, _time, ScreenSize / 2 - (_half.empty() ? 0 : 20),
             y + ClockHeight / 2 - 2);
    if (!_half.empty()) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_right);
        drawText(canvas, TextFont, SecondaryColor, TileColor, _half, ScreenSize - Margin - 10, y + ClockHeight - 18);
    }
}

void DashboardView::drawWeather(lgfx::LGFX_Sprite& canvas, int shift) const
{
    using Kind  = weather::Outlook::Kind;
    const int y = TileY + shift;
    const int x = Margin;
    canvas.fillSmoothRoundRect(x, y, TileWidth, TileHeight, TileRadius, TileColor);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    const int center = x + TileWidth / 2;
    if (_outlook.kind == Kind::None) {
        weather::drawSky(canvas, center, y + 28, 44, TileColor, weather::Sky::PartlyCloudy, false);
        drawText(canvas, SmallFont, SecondaryColor, TileColor, _has_place ? "Update" : "Set city", center, y + 58);
        return;
    }
    weather::drawSky(canvas, x + 27, y + 28, 40, TileColor, _outlook.sky, _outlook.night);
    if (_outlook.kind == Kind::Now) {
        drawText(canvas, TitleFont, TextColor, TileColor, degrees(_outlook.temperature), x + 71, y + 28);
        drawText(canvas, SmallFont, SecondaryColor, TileColor,
                 std::to_string(_outlook.maximum) + " / " + std::to_string(_outlook.minimum), center, y + 58);
        return;
    }
    // An old forecast only tells the day.
    drawText(canvas, TitleFont, TextColor, TileColor, degrees(_outlook.maximum), x + 71, y + 28);
    drawText(canvas, SmallFont, SecondaryColor, TileColor, "Low " + degrees(_outlook.minimum), center, y + 58);
}

void DashboardView::drawPet(lgfx::LGFX_Sprite& canvas, int shift) const
{
    const int y      = TileY + shift;
    const int center = PetX + TileWidth / 2;
    canvas.fillSmoothRoundRect(PetX, y, TileWidth, TileHeight, TileRadius, TileColor);
    pet::draw(canvas, _pet, center, y + 49, 38, {});
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    drawText(canvas, SmallFont, SecondaryColor, TileColor,
             _pet.stage() == pet::Stage::Egg ? "An egg" : pet::moodName(_pet.mood()), center, y + 60);
}

}  // namespace view
