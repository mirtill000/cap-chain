/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "dashboard.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <array>
#include <apps/app_alarms/alarm_service.h>
#include <apps/app_alarms/alarm_theme.h>
#include <apps/app_pet/pet_clock.h>
#include <apps/app_pet/pet_draw.h>
#include <apps/app_pet/pet_steps.h>
#include <apps/app_remotes/view/theme.h>
#include <apps/app_weather/weather_view.h>
#include <apps/common/gfx/image.h>
#include <apps/common/gfx/image_reader.h>
#include <apps/common/night/night.h>
#include <apps/common/audio/audio.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/moved_text/moved_text.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <tuple>
#include <utility>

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
constexpr int TileStep    = TileWidth + 12;

constexpr int SelectorPadding = 6;

// Half of those of the launcher.
constexpr int IconSize = 50;

// The same bar of the launcher.
constexpr int PanelX      = -7;
constexpr int PanelY      = 203;
constexpr int PanelWidth  = 254;
constexpr int PanelHeight = 45;
constexpr int PanelRadius = 23;

constexpr std::uint32_t RefreshMs = 1000;
// Only passing over the tile does not turn on Wi-Fi.
constexpr std::uint32_t UpdateAfterMs = 1000;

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

DashboardView::Rectangle DashboardView::placeOf(Item item) const
{
    if (item == Menu) {
        // Behind the bar.
        return {static_cast<float>(PanelX), static_cast<float>(PanelY), static_cast<float>(PanelWidth),
                static_cast<float>(PanelHeight), static_cast<float>(PanelRadius)};
    }
    return {static_cast<float>(Margin + (item - _first) * TileStep - SelectorPadding),
            static_cast<float>(TileY - SelectorPadding), static_cast<float>(TileWidth + SelectorPadding * 2),
            static_cast<float>(TileHeight + SelectorPadding * 2), static_cast<float>(TileRadius + SelectorPadding)};
}

// Moves the tiles only as much as needed.
void DashboardView::showTile(Item item)
{
    if (item != Menu) {
        _first = std::clamp(_first, item - 1, item);
    }
    _first = std::clamp(_first, 0, std::max(0, static_cast<int>(_tiles.size()) - 2));
}

bool DashboardView::isKind(Item item, launcher::Shortcut::Kind kind) const
{
    return item != Menu && _tiles[static_cast<std::size_t>(item)].shortcut.kind == kind;
}

DashboardView::~DashboardView()
{
    if (_update != nullptr) {
        _update->stop();
    }
}

void DashboardView::init(Item selected, std::optional<std::uint32_t> transitionColor, std::vector<ShortcutTile> tiles,
                         weather::ForecastUpdate& forecastUpdate)
{
    _tiles  = std::move(tiles);
    _update = &forecastUpdate;
    for (auto& tile : _tiles) {
        shrinkIcon(tile);
    }
    configure(_scroll, 0.4F, 0.25F);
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

    _selected        = selected < static_cast<Item>(_tiles.size()) ? selected : Menu;
    selected         = _selected;
    _selected_before = selected;
    showTile(selected);
    _scroll.teleport(static_cast<float>(_first * TileStep));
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
    if (weather::loadPlace(hal.loadAppText(weather::PlaceKey), place)) {
        _place = std::move(place);
    }
    weather::Forecast forecast;
    if (_place && weather::parseForecast(common::loadMovedText(common::SavedForecast), forecast)) {
        _forecast = std::move(forecast);
    }
    _pet.load(hal.loadAppText(pet::SavedKey));
    _status_bar.create();
    refresh();
    _refreshed_at = hal.millis();
    _selected_at  = _refreshed_at;
    _dirty        = true;
}

void DashboardView::select(Item item)
{
    _selected_at = GetHAL().millis();
    _tried       = false;
    _selected    = item;
    showTile(item);
    _scroll.move(static_cast<float>(_first * TileStep));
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
    // The menu too.
    const int count = static_cast<int>(_tiles.size()) + 1;
    switch (event) {
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            audio::play_ui_sfx(audio::UiSfx::Navigate);
            _selected_before = _selected;
            select((_selected + 1 + (event == input::KeyEvent::Next ? 1 : count - 1)) % count - 1);
            break;
        case input::KeyEvent::Home:
            if (_selected != Menu) {
                audio::play_ui_sfx(audio::UiSfx::Navigate);
                select(Menu);
            } else if (!_missed.empty()) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                alarms::service().clearMissed();
                _dirty = refresh() || _dirty;
            }
            break;
        case input::KeyEvent::OkPressed:
            _ok_down         = true;
            _selected_before = _selected;
            // To stop a macro there is no time to lose.
            if (!_ok_on_release || _macro.running()) {
                pressOk();
            }
            break;
        case input::KeyEvent::OkReleased:
            // Not the end of a press that began somewhere else.
            if (_ok_on_release && _ok_down) {
                pressOk();
            }
            break;
        default:
            break;
    }
}

void DashboardView::pressOk()
{
    _ok_down = false;
    if (_macro.running()) {
        // Only its own tile stops a macro.
        if (_selected != _macro_tile) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
            return;
        }
        audio::play_ui_sfx(audio::UiSfx::Back);
        _macro.stop();
        _dirty = true;
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    if (isKind(_selected, launcher::Shortcut::Kind::Macro)) {
        _macro_tile = _selected;
        _macro.start(_tiles[static_cast<std::size_t>(_selected)].shortcut.name);
        return;
    }
    open(_selected, colorOf(_selected));
}

void DashboardView::open(Item item, std::uint32_t color)
{
    _opening     = item;
    _phase       = Phase::Opening;
    _covering    = true;
    _cover_color = color;
    _cover.teleport(0.0F);
    _cover.move(1.0F);
}

void DashboardView::showHold(const std::string& name, float progress)
{
    if (name == _hold_name && progress == _hold_progress) {
        return;
    }
    if (_hold_name.empty() && _selected != _selected_before) {
        // It was not meant to move.
        select(_selected_before);
    }
    _hold_name     = name;
    _hold_progress = progress;
    _dirty         = true;
}

void DashboardView::openHeld(std::uint32_t color)
{
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    _ok_down = false;
    open(Held, color);
}

bool DashboardView::isWorking() const
{
    return _macro.running() || (_update != nullptr && _update->state() == weather::ForecastUpdate::State::Running);
}

std::string DashboardView::nameOf(Item item) const
{
    using Kind = launcher::Shortcut::Kind;
    if (item == Menu) {
        return "Menu";
    }
    const auto& shortcut = _tiles[static_cast<std::size_t>(item)].shortcut;
    switch (shortcut.kind) {
        case Kind::Weather:
            return "Weather";
        case Kind::Alarm:
            return "Alarm & Timer";
        case Kind::Pet:
            return "Pet";
        default:
            return shortcut.name;
    }
}

std::uint32_t DashboardView::colorOf(Item item) const
{
    return item == Menu ? night::palette().selector : _tiles[static_cast<std::size_t>(item)].color;
}

void DashboardView::updateWeather(std::uint32_t now)
{
    using State = weather::ForecastUpdate::State;
    if (_update->state() == State::Running) {
        const auto state = _update->update();
        if (state == State::Done) {
            _forecast = _update->forecast();
            _weather_note.clear();
            refresh();
            _dirty = true;
        } else if (state == State::Failed) {
            _weather_note = _update->message();
            _dirty        = true;
        }
        return;
    }
    DateTime date;
    if (!isKind(_selected, launcher::Shortcut::Kind::Weather) || _phase != Phase::Ready || _tried || !_place ||
        now - _selected_at < UpdateAfterMs || !GetHAL().getDateTime(date)) {
        return;
    }
    _tried = true;
    if (_update->wanted(_forecast, pet::secondsNow(0) / 60)) {
        _update->start(*_place);
        _weather_note = "Updating...";
        _dirty        = true;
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
    std::string next_alarm;
    if (const std::int64_t minute = pet::secondsNow(-1) / 60; minute > 0) {
        if (const auto ring = alarms::nextRing(alarms::service().saved(), minute); ring) {
            const int time_of_day = static_cast<int>(*ring % (24 * 60));
            next_alarm            = alarms::timeText(time_of_day / 60, time_of_day % 60);
        }
    }
    std::string missed;
    if (const auto minute = alarms::service().missed(); minute) {
        const int time_of_day = static_cast<int>(*minute % (24 * 60));
        missed                = alarms::timeText(time_of_day / 60, time_of_day % 60);
    }
    const bool changed = time != _time || missed != _missed || next_alarm != _next_alarm || half != _half ||
                         date != _date || outlook.kind != _outlook.kind || outlook.maximum != _outlook.maximum ||
                         outlook.minimum != _outlook.minimum;
    _time       = std::move(time);
    _half       = std::move(half);
    _date       = std::move(date);
    _missed     = std::move(missed);
    _next_alarm = std::move(next_alarm);
    _outlook    = outlook;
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
    updateWeather(now);
    _dirty = _macro.update(now) || _dirty;
    _dirty = _status_bar.update() || _dirty;

    const float seconds = static_cast<float>(now) / 1000.0F;
    for (auto* value : {&_selector[0], &_selector[1], &_selector[2], &_selector[3], &_scroll, &_entrance, &_cover}) {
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
            const auto opened = onOpen;
            opened(_opening);
        }
    }
}

void DashboardView::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(night::palette().background);
    canvas.setTextSize(1);
    const float hidden = 1.0F - _entrance.directValue();
    // The lower ones come from farther away.
    drawClock(canvas, roundToInt(hidden * 120.0F));

    gfx::fillSmoothRoundRect(
        canvas, roundToInt(_selector[0].directValue()), roundToInt(_selector[1].directValue()),
        std::max(2, roundToInt(_selector[2].directValue())), std::max(2, roundToInt(_selector[3].directValue())),
        _selected == Menu ? PanelRadius : TileRadius + SelectorPadding,
        _selected == Menu && _selector[1].done() ? night::palette().panel : night::palette().selector);
    const int scroll = roundToInt(_scroll.directValue());
    for (Item item = 0; item < static_cast<Item>(_tiles.size()); ++item) {
        const int x = Margin + item * TileStep - scroll;
        if (x > -TileWidth && x < ScreenSize) {
            drawTile(canvas, item, x, TileY + roundToInt(hidden * (item == _first ? 180.0F : 220.0F)));
        }
    }

    const int panel = PanelY + roundToInt(std::max(0.0F, hidden) * 40.0F);
    gfx::fillSmoothRoundRect(canvas, PanelX, panel, PanelWidth, PanelHeight, PanelRadius, night::palette().panel);
    canvas.setTextDatum(lgfx::textdatum_t::top_center);
    if (_hold_name.empty()) {
        drawText(canvas, TitleFont, 0xFFFFFF, night::palette().panel, nameOf(_selected), ScreenSize / 2, panel + 11);
    } else {
        drawHold(canvas, panel);
    }

    // The date takes the place of the small time.
    StatusBarPalette status;
    status.background = night::palette().background;
    status.foreground = night::palette().status;
    _status_bar.draw(canvas, status);
    canvas.fillRect(60, 0, 120, 24, night::palette().background);
    if (_missed.empty()) {
        drawText(canvas, SmallFont, night::palette().status, night::palette().background, _date, ScreenSize / 2, 6);
    } else {
        drawMissed(canvas);
    }

    if (_covering) {
        const float grown     = std::clamp(_cover.directValue(), 0.0F, 1.0F);
        const auto start      = placeOf(_opening == Held ? Menu : _opening);
        const auto mix        = [grown](float from, float to) { return roundToInt(from + (to - from) * grown); };
        constexpr auto Screen = static_cast<float>(ScreenSize);
        if (grown > 0.01F) {
            gfx::fillSmoothRoundRect(canvas, mix(start.x, 0.0F), mix(start.y, 0.0F), mix(start.width, Screen),
                                     mix(start.height, Screen), std::max(1, mix(start.radius, 0.0F)), _cover_color);
        }
    }
}

void DashboardView::drawHold(lgfx::LGFX_Sprite& canvas, int y) const
{
    const auto& colors = night::palette();
    const int filled   = std::clamp(roundToInt(_hold_progress * ScreenSize), 0, ScreenSize);
    // Both parts have the shape of the bar, and the text has the color of its part behind.
    for (const auto& [left, width, color] :
         {std::tuple{0, filled, colors.selector}, std::tuple{filled, ScreenSize - filled, colors.panel}}) {
        if (width <= 0) {
            continue;
        }
        canvas.setClipRect(left, 0, width, ScreenSize);
        gfx::fillSmoothRoundRect(canvas, PanelX, y, PanelWidth, PanelHeight, PanelRadius, color);
        drawText(canvas, TitleFont, 0xFFFFFF, color, _hold_name, ScreenSize / 2, y + 11);
    }
    canvas.clearClipRect();
}

void DashboardView::drawMissed(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Height   = 22;
    constexpr int Longest  = 142;
    const std::string text = "Missed alarm " + _missed;
    canvas.setFont(&SmallFont);
    const bool fits         = canvas.textWidth(text.c_str()) <= Longest;
    const std::string shown = fits ? text : "Missed " + _missed;
    const int width         = canvas.textWidth(shown.c_str()) + 18;
    gfx::fillSmoothRoundRect(canvas, (ScreenSize - width) / 2, 3, width, Height, Height / 2, alarms::Theme.accent);
    canvas.setTextDatum(lgfx::textdatum_t::top_center);
    drawText(canvas, SmallFont, 0xFFFFFFU, alarms::Theme.accent, shown, ScreenSize / 2, 6);
}

void DashboardView::drawClock(lgfx::LGFX_Sprite& canvas, int shift) const
{
    const int y = ClockY + shift;
    gfx::fillSmoothRoundRect(canvas, Margin, y, ScreenSize - Margin * 2, ClockHeight, TileRadius,
                             night::palette().tile);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    drawText(canvas, ClockFont, night::palette().text, night::palette().tile, _time,
             ScreenSize / 2 - (_half.empty() ? 0 : 20), y + ClockHeight / 2 - 2);
    if (!_half.empty()) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_right);
        drawText(canvas, TextFont, night::palette().secondary, night::palette().tile, _half, ScreenSize - Margin - 10,
                 y + ClockHeight - 18);
    }
}

void DashboardView::drawWeather(lgfx::LGFX_Sprite& canvas, int x, int y) const
{
    using Kind = weather::Outlook::Kind;
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    const int center = x + TileWidth / 2;
    // What happened to the update takes the place of the lower line.
    const auto caption = [this](std::string text) { return _weather_note.empty() ? std::move(text) : _weather_note; };
    if (_outlook.kind == Kind::None) {
        weather::drawSky(canvas, center, y + 28, 44, night::palette().tile, weather::Sky::PartlyCloudy, false);
        drawText(canvas, SmallFont, night::palette().secondary, night::palette().tile,
                 caption(_place ? "Update" : "Set city"), center, y + 58);
        return;
    }
    weather::drawSky(canvas, x + 27, y + 28, 40, night::palette().tile, _outlook.sky, _outlook.night);
    if (_outlook.kind == Kind::Now) {
        drawText(canvas, TitleFont, night::palette().text, night::palette().tile, degrees(_outlook.temperature), x + 71,
                 y + 28);
        drawText(canvas, SmallFont, night::palette().secondary, night::palette().tile,
                 caption(std::to_string(_outlook.maximum) + " / " + std::to_string(_outlook.minimum)), center, y + 58);
        return;
    }
    // An old forecast only tells the day.
    drawText(canvas, TitleFont, night::palette().text, night::palette().tile, degrees(_outlook.maximum), x + 71,
             y + 28);
    drawText(canvas, SmallFont, night::palette().secondary, night::palette().tile,
             caption("Low " + degrees(_outlook.minimum)), center, y + 58);
}

void DashboardView::drawAlarm(lgfx::LGFX_Sprite& canvas, int x, int y) const
{
    const int center       = x + TileWidth / 2;
    const auto& colors     = night::palette();
    const bool on          = !_next_alarm.empty();
    const auto bell        = on ? alarms::Theme.accent : colors.secondary;
    const std::string time = on ? _next_alarm : "Off";
    canvas.setFont(&TitleFont);
    // The bell and the time, together in the middle.
    const int left = center - (canvas.textWidth(time.c_str()) + 26) / 2;
    gfx::fillSmoothCircle(canvas, left + 9, y + 19, 2, bell);
    gfx::fillSmoothRoundRect(canvas, left + 3, y + 20, 13, 16, 6, bell);
    gfx::fillSmoothRoundRect(canvas, left, y + 32, 19, 5, 2, bell);
    gfx::fillSmoothCircle(canvas, left + 9, y + 38, 2, bell);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    drawText(canvas, TitleFont, colors.text, colors.tile, time, left + 26, y + 28);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    drawText(canvas, SmallFont, colors.secondary, colors.tile, on ? "Next alarm" : "No alarm", center, y + 58);
}

void DashboardView::drawTile(lgfx::LGFX_Sprite& canvas, Item item, int x, int y) const
{
    using Kind       = launcher::Shortcut::Kind;
    const auto& tile = _tiles[static_cast<std::size_t>(item)];
    const int center = x + TileWidth / 2;
    gfx::fillSmoothRoundRect(canvas, x, y, TileWidth, TileHeight, TileRadius, night::palette().tile);
    std::string text;
    switch (tile.shortcut.kind) {
        case Kind::Weather:
            drawWeather(canvas, x, y);
            return;
        case Kind::Alarm:
            drawAlarm(canvas, x, y);
            return;
        case Kind::Pet:
            pet::draw(canvas, _pet, center, y + 49, 38, {}, pet::home().used());
            text = _pet.stage() == pet::Stage::Egg ? "An egg" : pet::moodName(_pet.mood());
            break;
        case Kind::Macro:
            drawMacro(canvas, item, x, y);
            text = item != _macro_tile || _macro.text().empty() ? tile.shortcut.name : _macro.text();
            break;
        case Kind::App:
            if (!tile.smallIcon.empty()) {
                canvas.pushImage(center - IconSize / 2, y + 3, IconSize, IconSize, tile.smallIcon.data());
            }
            text = tile.shortcut.name;
            break;
    }
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&SmallFont);
    drawText(canvas, SmallFont, night::palette().secondary, night::palette().tile,
             fitText(canvas, &SmallFont, text, TileWidth - 14), center, y + 60);
}

// Each point is the average of four.
void DashboardView::shrinkIcon(ShortcutTile& tile)
{
    const auto* icon = tile.icon;
    tile.smallIcon.clear();
    if (tile.shortcut.kind != launcher::Shortcut::Kind::App || icon == nullptr || icon->width != IconSize * 2 ||
        icon->height != IconSize * 2) {
        return;
    }
    std::array<std::uint16_t, IconSize * 4> rows;
    gfx::ImageReader reader(*icon);
    tile.smallIcon.reserve(static_cast<std::size_t>(IconSize) * IconSize);
    for (int y = 0; y < IconSize && reader.read(rows.data(), rows.size()); ++y) {
        gfx::replaceIconBackground(rows.data(), rows.size(), night::palette().tile);
        const auto* pixels = reinterpret_cast<const lgfx::swap565_t*>(rows.data());
        for (int x = 0; x < IconSize; ++x) {
            const auto* corner = pixels + x * 2;
            int red            = 0;
            int green          = 0;
            int blue           = 0;
            for (const auto* pixel : {corner, corner + 1, corner + IconSize * 2, corner + IconSize * 2 + 1}) {
                red += pixel->R8();
                green += pixel->G8();
                blue += pixel->B8();
            }
            tile.smallIcon.emplace_back(static_cast<std::uint8_t>(red / 4), static_cast<std::uint8_t>(green / 4),
                                        static_cast<std::uint8_t>(blue / 4));
        }
    }
}

// A button to press, which fills up while the signals leave.
void DashboardView::drawMacro(lgfx::LGFX_Sprite& canvas, Item item, int tile_x, int y) const
{
    constexpr int Width  = 54;
    constexpr int Height = 36;
    const int x          = tile_x + (TileWidth - Width) / 2;
    const int top        = y + 10;
    const int middle     = top + Height / 2;
    const bool running   = item == _macro_tile && _macro.running();
    gfx::fillSmoothRoundRect(canvas, x, top, Width, Height, Height / 2,
                             running ? remotes::TrackColor : remotes::AccentColor);
    if (running) {
        const int filled = roundToInt(_macro.progress() * static_cast<float>(Width));
        if (filled > 0) {
            gfx::fillSmoothRoundRect(canvas, x, top, std::max(filled, Height), Height, Height / 2,
                                     remotes::AccentColor);
        }
    }
    const float left = static_cast<float>(x + Width / 2);
    const auto line  = [&canvas, middle](float x0, float y0, float x1, float y1) {
        const auto base = static_cast<float>(middle);
        gfx::drawWideLine(canvas, x0, base + y0, x1, base + y1, 2.5F, 0xFFFFFFU);
    };
    if (item == _macro_tile && _macro.sent()) {
        line(left - 9.0F, 0.0F, left - 2.0F, 7.0F);
        line(left - 2.0F, 7.0F, left + 10.0F, -6.0F);
        return;
    }
    // Waves leaving a remote.
    gfx::fillSmoothCircle(canvas, x + Width / 2 - 9, middle, 4, 0xFFFFFFU);
    for (int wave = 0; wave < 2; ++wave) {
        const int radius = 11 + wave * 8;
        gfx::fillArc(canvas, x + Width / 2 - 9, middle, radius, radius + 3, -40, 40, 0xFFFFFFU);
    }
}

}  // namespace view
