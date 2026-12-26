/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "weather_data.h"
#include "weather_view.h"

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/name_view/name_view.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>
#include <vector>

class AppWeather : public mooncake::AppAbility {
public:
    AppWeather();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Forecast,
        Menu,
        TypeCity,
        Places,
    };

    // What to ask for once connected.
    enum class Request : std::uint8_t {
        None,
        Forecast,
        Places,
    };

    void show(Page page);
    void showForecast();
    void request(Request request);
    void updateRequest();
    void fail(std::string message);
    void finishRequest();
    bool busy() const
    {
        return _request != Request::None;
    }

    std::uint32_t _theme_color = weather::Theme.background;
    common::Connection _connection;
    common::Worker _worker;
    input::KeyManager _key_manager;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::NameView> _name_view;

    Page _page       = Page::Forecast;
    Request _request = Request::None;
    bool _asked      = false;
    std::string _error;
    std::string _search;
    std::optional<weather::Place> _place;
    std::optional<weather::Forecast> _forecast;
    std::vector<weather::Place> _places;
    std::uint32_t _requested_at = 0;
};
