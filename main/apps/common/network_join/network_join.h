/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/name_view/name_view.h>
#include <cstdint>
#include <hal/hal.h>
#include <optional>
#include <string>
#include <vector>

// Types the password of a network, tries it and saves it only if it is right. Used by Settings and Wi-Fi Scan.
class NetworkJoin {
public:
    enum class Result : std::uint8_t {
        Active,
        // Left with the red button, or an open network that did not answer: a toast tells why.
        Cancelled,
        Saved,
    };

    explicit NetworkJoin(const ::view::ListTheme& theme);
    ~NetworkJoin();
    NetworkJoin(const NetworkJoin&)            = delete;
    NetworkJoin& operator=(const NetworkJoin&) = delete;

    // Why this network cannot be joined, or null.
    static const char* refusal(const WifiNetwork& network, const std::vector<std::string>& saved);
    static void showFailure(const char* message);

    // It also stops the scan. False if the radio is busy, after a toast.
    bool start(const WifiNetwork& network);
    void handleInput(input::KeyEvent event);
    // Draws as well.
    void update(std::uint32_t now);

    Result result() const
    {
        return _result;
    }
    bool done() const
    {
        return _step == Step::Done;
    }
    std::uint32_t background() const;

private:
    enum class Step : std::uint8_t {
        Type,
        Try,
        Done,
    };

    bool join(const std::string& password);
    void drawMessage() const;

    ::view::ListTheme _theme;
    std::optional<::view::NameView> _typing;
    std::string _name;
    Step _step     = Step::Type;
    Result _result = Result::Active;
    bool _dirty    = true;
};
