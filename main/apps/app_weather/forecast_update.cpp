/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "forecast_update.h"

#include <apps/common/moved_text/moved_text.h>
#include <hal/hal.h>
#include <memory>
#include <utility>

namespace {

constexpr std::int64_t OldMinutes  = 30;
constexpr std::uint32_t IntervalMs = 30 * 60 * 1000;

}  // namespace

namespace weather {

bool ForecastUpdate::wanted(const std::optional<Forecast>& forecast, std::int64_t minutes) const
{
    // The forecast of a place in another time zone looks always old.
    if (_updated_at && GetHAL().millis() - *_updated_at < IntervalMs) {
        return false;
    }
    if (!forecast) {
        return true;
    }
    const std::int64_t age = minutes - forecast->minutes;
    return age >= OldMinutes || age <= -OldMinutes;
}

void ForecastUpdate::start(const Place& place)
{
    stop();
    _url   = forecastUrl(place);
    _asked = false;
    _state = State::Running;
    _connection.start();
}

void ForecastUpdate::stop()
{
    _worker.detach();
    _connection.stop();
    _state = State::Idle;
}

void ForecastUpdate::finish(State state, const char* message)
{
    stop();
    _state   = state;
    _message = message;
}

ForecastUpdate::State ForecastUpdate::update()
{
    if (_state != State::Running) {
        return _state;
    }
    _worker.poll();
    if (_state != State::Running) {
        return _state;
    }
    const auto connection = _connection.update();
    if (connection == common::Connection::State::NotSetUp) {
        finish(State::Failed, "Set up Wi-Fi");
    } else if (connection == common::Connection::State::Failed) {
        finish(State::Failed, "No network");
    } else if (connection == common::Connection::State::Connected && !_asked) {
        _asked    = true;
        auto body = std::make_shared<std::string>();
        _worker.post([url = _url, body]() { return GetHAL().httpGet(url, MaximumAnswerSize, *body); },
                     [this, body](bool success) {
                         Forecast forecast;
                         if (!success || !parseForecast(*body, forecast)) {
                             finish(State::Failed, "No answer");
                             return;
                         }
                         _forecast   = std::move(forecast);
                         _updated_at = GetHAL().millis();
                         finish(State::Done, "");
                         if (body->size() <= MaximumSavedSize) {
                             _worker.post([body]() { return common::saveMovedText(common::SavedForecast, *body); });
                         }
                     });
    }
    return _state;
}

}  // namespace weather
