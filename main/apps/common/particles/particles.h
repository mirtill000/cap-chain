/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// A fixed number of small moving dots: a new one takes the place of the oldest. No dependency on the display.
namespace particles {

struct Particle {
    float x = 0.0F;
    float y = 0.0F;
    // Pixels per second.
    float speedX = 0.0F;
    float speedY = 0.0F;
    // Seconds.
    float left = 0.0F;
    float life = 1.0F;
    // Pixels, smaller and smaller until the end.
    float radius        = 3.0F;
    std::uint32_t color = 0;

    bool alive() const
    {
        return left > 0.0F;
    }
    float currentRadius() const
    {
        return radius * left / life;
    }
};

template <std::size_t Count>
class Particles {
public:
    void clear()
    {
        _items = {};
        _next  = 0;
    }

    void add(const Particle& particle)
    {
        _items[_next] = particle;
        _next         = (_next + 1) % Count;
    }

    // The seed makes each burst different.
    void burst(float x, float y, int count, float speed, float seconds, float radius, std::uint32_t color,
               std::uint32_t seed)
    {
        std::uint32_t state = seed | 1U;
        const auto part     = [&state]() {
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            return static_cast<float>(state >> 16U) / 65535.0F;
        };
        for (int index = 0; index < count; ++index) {
            const float angle = 6.2831853F * (static_cast<float>(index) + part()) / static_cast<float>(count);
            const float pace  = speed * (0.4F + 0.6F * part());
            const float life  = seconds * (0.6F + 0.4F * part());
            add({x, y, std::cos(angle) * pace, std::sin(angle) * pace, life, life, radius, color});
        }
    }

    void step(float seconds, float gravity = 0.0F, float drag = 0.0F)
    {
        const float kept = drag * seconds < 1.0F ? 1.0F - drag * seconds : 0.0F;
        for (auto& item : _items) {
            if (!item.alive()) {
                continue;
            }
            item.speedX *= kept;
            item.speedY = item.speedY * kept + gravity * seconds;
            item.x += item.speedX * seconds;
            item.y += item.speedY * seconds;
            item.left -= seconds;
        }
    }

    const std::array<Particle, Count>& items() const
    {
        return _items;
    }

private:
    std::array<Particle, Count> _items{};
    std::size_t _next = 0;
};

}  // namespace particles
