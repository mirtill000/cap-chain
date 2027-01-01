/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/frame_log/frame_log.h>

using frame_log::Meter;
using frame_log::Part;

int main()
{
    Meter meter;
    Meter::Microseconds now = 1000;
    // 200 pictures of 20 ms: 12 of drawing, 3 of display. One stops for 100 ms in the light, inside the moves.
    meter.turn(now);
    for (int picture = 0; picture < 200; ++picture) {
        const bool slow = picture == 50;
        now += 1000;
        if (slow) {
            const auto before = meter.change(Part::Light, now);
            now += 100000;
            CHECK(meter.change(before, now) == Part::Light);
        }
        auto before = meter.change(Part::Drawing, now);
        now += 12000;
        meter.change(before, now);
        before = meter.change(Part::Display, now);
        now += 3000;
        meter.change(before, now);
        now += 4000;
        meter.turn(now);
        meter.count(slow ? 120 : 20);
    }
    CHECK(meter.framesPerSecond() == 48);
    meter.save("Long");
    CHECK(frame_log::games().size() == 1);
    const auto& game = frame_log::games().front();
    CHECK(game.drawingMs == 12);
    CHECK(game.displayMs == 3);
    CHECK(game.wholeMs == 21);
    CHECK(game.slowestMs == 120);
    CHECK(game.blame == Part::Light);
    CHECK(game.blameMs == 100);

    // Too short, and then forgotten.
    meter.reset();
    CHECK(meter.empty());
    meter.count(50);
    meter.save("Short");
    CHECK(frame_log::games().size() == 1);
    return finish();
}
