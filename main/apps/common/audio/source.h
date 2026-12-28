/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace audio {

// A sound without an end, calculated in the task of the audio: it must be quick and must not wait.
class Source {
public:
    virtual ~Source() = default;

    virtual void render(std::int16_t* output, std::size_t count) = 0;
    // False when it gives nothing but silence.
    virtual bool playing() const = 0;
};

}  // namespace audio
