/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/flight/ghost_track.h>
#include <cmath>
#include <string>

using flight::Track;
using flight::TrackPoint;

namespace {

constexpr float Step = 1.0F / 60.0F;

TrackPoint placeAt(float time)
{
    return {time * 21.0F, std::sin(time * 0.4F) * 200.0F, 60.0F + 20.0F * std::cos(time * 0.3F), time * 25.0F,
            static_cast<int>(time * 3.0F)};
}

Track flown(float seconds)
{
    Track track(0.25F);
    track.start(0xFEDCBA98U);
    for (int step = 0; static_cast<float>(step) * Step < seconds; ++step) {
        track.add(placeAt(static_cast<float>(step) * Step), Step);
    }
    track.finish(1234);
    return track;
}

void testTrack()
{
    const Track track = flown(170.0F);
    CHECK(!track.empty() && track.seconds() > 168.0F && track.seconds() < 172.0F);
    CHECK(!track.at(-0.1F) && !track.at(track.seconds() + 0.1F));
    for (float time = 0.0F; time < track.seconds(); time += 0.37F) {
        const auto seen = track.at(time);
        const auto real = placeAt(time);
        CHECK(seen.has_value());
        CHECK(std::abs(seen->x - real.x) < 1.0F && std::abs(seen->y - real.y) < 1.5F);
        CHECK(std::abs(seen->height - real.height) < 0.5F);
        CHECK(std::abs(std::remainder(seen->angle - real.angle, 360.0F)) < 1.5F);
        CHECK(std::abs(seen->score - real.score) <= 1);
    }
}

void testFile()
{
    const Track track       = flown(60.0F);
    const std::string bytes = track.save();
    CHECK(bytes.size() < Track::Bytes);
    Track read(0.25F);
    CHECK(read.load(bytes));
    CHECK(read.seed() == 0xFEDCBA98U && read.score() == 1234 && read.save() == bytes);

    // Nothing of a file that is not whole.
    for (const std::size_t size : {std::size_t{0}, std::size_t{3}, std::size_t{16}, bytes.size() - 1}) {
        CHECK(!read.load(bytes.substr(0, size)) && read.empty());
    }
    std::string wrong = bytes;
    wrong[0]          = 'X';
    CHECK(!read.load(wrong));
    wrong     = bytes;
    wrong[12] = static_cast<char>(wrong[12] + 1);
    CHECK(!read.load(wrong));
    wrong     = bytes;
    wrong[14] = 0x7F;
    CHECK(!read.load(wrong));
}

void testLimits()
{
    Track longest = flown(400.0F);
    CHECK(longest.save().size() == Track::Bytes);
    Track other(0.25F);
    CHECK(other.empty() && !other.at(0.0F) && other.seconds() == 0.0F && other.last().x == 0.0F);
    other.swap(longest);
    CHECK(longest.empty() && other.score() == 1234);
    Track far(0.25F);
    far.start(1);
    far.add({1e9F, -1e9F, 0.0F, 0.0F, 1 << 30}, Step);
    far.add({1e9F, -1e9F, 0.0F, 0.0F, 1 << 30}, 1.0F);
    CHECK(far.at(0.0F)->x == 8000.0F && far.at(0.0F)->score == 32000);
}

}  // namespace

int main()
{
    testTrack();
    testFile();
    testLimits();
    return finish();
}
