/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "weather_data.h"

#include <apps/common/connection/connection.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <optional>
#include <string>

namespace weather {

inline constexpr std::size_t MaximumSavedSize = 2000;

// Asks for the forecast of the saved place outside the Weather app, and saves it. Wi-Fi is on only meanwhile.
class ForecastUpdate {
public:
    enum class State : std::uint8_t {
        Idle,
        Running,
        Done,
        Failed,
    };

    ~ForecastUpdate()
    {
        stop();
    }

    // True when the forecast is old and was not updated a short time ago. The time is in minutes, as in the forecast.
    bool wanted(const std::optional<Forecast>& forecast, std::int64_t minutes) const;
    void start(const Place& place);
    void stop();
    State update();

    State state() const
    {
        return _state;
    }
    // After Done.
    const Forecast& forecast() const
    {
        return _forecast;
    }
    // A short reason, after Failed.
    const char* message() const
    {
        return _message;
    }

private:
    void finish(State state, const char* message);

    common::Connection _connection;
    common::Worker _worker;
    State _state = State::Idle;
    bool _asked  = false;
    std::string _url;
    Forecast _forecast;
    const char* _message = "";
    std::optional<std::uint32_t> _updated_at;
};

}  // namespace weather
