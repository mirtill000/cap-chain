/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_pet/pet.h>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The pet goes to see the other device. It is never really gone: the one at home stays saved and gets what happens to
// it, and what travels is a copy. So nothing is lost or doubled when the link breaks. No dependency on the hardware.
namespace pet_visit {

enum class Kind : std::uint8_t {
    // With the text of the pet.
    Arrives = 1,
    // It was called back.
    Leaves,
    Treat,
    Ball,
    // With another pet to play with.
    BallTogether,
};

using Message = std::vector<std::uint8_t>;

enum class Result : std::uint8_t {
    Done,
    Nobody,
    // It does not want it now.
    Refused,
    StillAnEgg,
};

enum Event : std::uint8_t {
    GuestCame = 1U << 0U,
    GuestLeft = 1U << 1U,
    GotTreat  = 1U << 2U,
    GotBall   = 1U << 3U,
};

class Visit {
public:
    // The pet of this device, already brought up to now.
    void start(const pet::Pet& own);

    Result send();
    Result call();
    // To those that are here.
    Result treat();
    Result ball();
    // Returns events.
    std::uint8_t receive(const Message& message);
    // The link is gone: everybody is at home again.
    void alone();
    std::optional<Message> takeMessage();

    const pet::Pet& own() const
    {
        return _own;
    }
    pet::Pet& own()
    {
        return _own;
    }
    bool away() const
    {
        return _away;
    }
    const std::optional<pet::Pet>& guest() const
    {
        return _guest;
    }
    // It has to be saved.
    bool takeChanged();

private:
    void tell(Kind kind, const std::string& text = {});

    pet::Pet _own;
    std::optional<pet::Pet> _guest;
    bool _away    = false;
    bool _changed = false;
    std::vector<Message> _outgoing;
};

}  // namespace pet_visit
