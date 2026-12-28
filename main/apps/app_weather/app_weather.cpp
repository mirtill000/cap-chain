/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_weather.h"

#include "forecast_update.h"

#include <apps/common/audio/audio.h>
#include <apps/common/moved_text/moved_text.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using weather::PlaceKey;

namespace {

constexpr std::size_t MaximumCitySize     = 20;
constexpr std::uint32_t RefreshIntervalMs = 15 * 60 * 1000;

}  // namespace

AppWeather::AppWeather()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Weather";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_weather);
    app_info.userData = &_theme_color;
}

void AppWeather::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWeather::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _request     = Request::None;
    _error.clear();
    _place.reset();
    _forecast.reset();
    weather::Place place;
    if (!weather::loadPlace(GetHAL().loadAppText(PlaceKey), place)) {
        show(Page::TypeCity);
        return;
    }
    _place = std::move(place);
    weather::Forecast forecast;
    if (weather::parseForecast(common::loadMovedText(common::SavedForecast), forecast)) {
        _forecast = std::move(forecast);
    }
    show(Page::Forecast);
    request(Request::Forecast);
}

void AppWeather::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    _worker.poll();
    updateRequest();

    switch (_page) {
        case Page::Forecast:
            if (event == input::KeyEvent::Home) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                close();
            } else if (event == input::KeyEvent::OkPressed) {
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                show(Page::Menu);
            } else if (!busy() && now - _requested_at >= RefreshIntervalMs) {
                request(Request::Forecast);
            }
            break;

        case Page::Menu:
            if (event == input::KeyEvent::Home) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                show(Page::Forecast);
            } else if (event == input::KeyEvent::OkPressed) {
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                if (_list->selected() == 0) {
                    show(Page::Forecast);
                    request(Request::Forecast);
                } else {
                    finishRequest();
                    show(Page::TypeCity);
                }
            } else {
                _list->handleInput(event);
                _list->update(now);
            }
            break;

        case Page::TypeCity:
            if (event == input::KeyEvent::Home) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                if (_place) {
                    // The request was given up to change the city.
                    show(Page::Forecast);
                    request(Request::Forecast);
                } else {
                    close();
                }
            } else if (_name_view->handleInput(event) == ::view::NameView::Result::Done) {
                _search = _name_view->name();
                _places.clear();
                show(Page::Places);
                request(Request::Places);
            } else {
                _name_view->update(now);
            }
            break;

        case Page::Places:
            if (event == input::KeyEvent::Home) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                finishRequest();
                show(Page::TypeCity);
            } else if (event == input::KeyEvent::OkPressed && !_places.empty()) {
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                _place = _places[_list->selected()];
                _forecast.reset();
                _worker.post([]() { return common::saveMovedText(common::SavedForecast, ""); });
                GetHAL().saveAppText(PlaceKey, weather::savePlace(*_place));
                show(Page::Forecast);
                request(Request::Forecast);
            } else if (event == input::KeyEvent::OkPressed && !busy()) {
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                request(Request::Places);
            } else {
                _list->handleInput(event);
                _list->update(now);
            }
            break;
    }
}

void AppWeather::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    finishRequest();
    _list.reset();
    _name_view.reset();
    std::vector<weather::Place>().swap(_places);
}

void AppWeather::show(Page page)
{
    _page = page;
    _list.reset();
    _name_view.reset();
    switch (page) {
        case Page::Forecast:
            showForecast();
            break;
        case Page::Menu:
            _list = std::make_unique<::view::ListView>(weather::Theme);
            _list->setHeader("Weather", false);
            _list->setRows({{"Refresh", _place ? _place->name : "", -1}, {"Change city", "Open-Meteo.com", -1}});
            break;
        case Page::TypeCity:
            _name_view = std::make_unique<::view::NameView>(weather::Theme, "City", MaximumCitySize);
            break;
        case Page::Places:
            _list = std::make_unique<::view::ListView>(weather::Theme);
            _list->setHeader(_search, true);
            _list->setMessage("Connecting...");
            break;
    }
}

void AppWeather::showForecast()
{
    weather::Content content;
    content.place    = _place ? _place->name : "";
    content.forecast = _forecast;
    if (busy()) {
        content.message = _connection.state() == common::Connection::State::Connected ? "Loading..." : "Connecting...";
        content.status  = "Updating...";
    } else if (!_error.empty()) {
        content.message = _error;
        content.hint    = "OK for more";
        content.status  = _error + (_forecast ? ", " + _forecast->time : "");
    } else if (_forecast) {
        content.status = _place ? _place->region : "";
    }
    weather::draw(content);
}

/* --------------------------------- Requests -------------------------------- */

void AppWeather::request(Request request)
{
    finishRequest();
    _error.clear();
    _request      = request;
    _asked        = false;
    _requested_at = GetHAL().millis();
    _connection.start();
    if (_page == Page::Forecast) {
        showForecast();
    } else if (_page == Page::Places) {
        _list->setHeader(_search, true);
        _list->setMessage("Connecting...");
    }
}

void AppWeather::finishRequest()
{
    _request = Request::None;
    _worker.detach();
    _connection.stop();
}

void AppWeather::fail(std::string message)
{
    finishRequest();
    audio::play_ui_sfx(audio::UiSfx::Boundary);
    _error = std::move(message);
    if (_page == Page::Forecast) {
        showForecast();
    } else if (_page == Page::Places) {
        _list->setHeader("OK to retry", false);
        _list->setMessage(_error);
    }
}

void AppWeather::updateRequest()
{
    if (!busy()) {
        return;
    }
    const auto state = _connection.update();
    if (state == common::Connection::State::NotSetUp || state == common::Connection::State::Failed) {
        fail(_connection.message());
        return;
    }
    if (state != common::Connection::State::Connected || _asked) {
        return;
    }

    _asked                = true;
    const bool searching  = _request == Request::Places;
    const std::string url = searching ? weather::searchUrl(_search) : weather::forecastUrl(*_place);
    if (searching) {
        _list->setMessage("Searching...");
    } else if (_page == Page::Forecast) {
        showForecast();
    }
    auto body = std::make_shared<std::string>();
    _worker.post([url, body]() { return GetHAL().httpGet(url, weather::MaximumAnswerSize, *body); },
                 [this, searching, body](bool success) {
                     if (searching) {
                         if (!success || !weather::parsePlaces(*body, _places)) {
                             fail("No answer");
                             return;
                         }
                         finishRequest();
                         std::vector<::view::ListRow> rows;
                         for (const auto& place : _places) {
                             rows.push_back({place.name, place.region, -1});
                         }
                         _list->setHeader(_places.empty() ? _search : "Choose the place", false);
                         _list->setMessage("Not found");
                         _list->setRows(std::move(rows));
                         return;
                     }
                     weather::Forecast forecast;
                     if (!success || !weather::parseForecast(*body, forecast)) {
                         fail("No answer");
                         return;
                     }
                     finishRequest();
                     _forecast = std::move(forecast);
                     if (body->size() <= weather::MaximumSavedSize) {
                         _worker.post([body]() { return common::saveMovedText(common::SavedForecast, *body); });
                     }
                     if (_page == Page::Forecast) {
                         showForecast();
                     }
                 });
}
