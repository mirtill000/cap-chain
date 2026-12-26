/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/common/flight/camera.h>
#include <apps/common/flight/flight_model.h>
#include <random>

using namespace flight;

namespace {

constexpr float Step = 1.0F / 60.0F;

State fly(FlightModel& model, const Controls& controls, float seconds, const Air& air = {})
{
    for (int index = 0; index < static_cast<int>(std::lround(seconds / Step)); ++index) {
        model.step(controls, air, Step);
    }
    return model.state();
}

State cruising()
{
    State state;
    state.height = 200.0F;
    state.speed  = 30.0F;
    return state;
}

void model()
{
    // Level flight settles where power and drag are equal.
    FlightModel level;
    level.start(cruising());
    const State settled = fly(level, {0.0F, 0.0F, 0.6F, false}, 60.0F);
    CHECK_NEAR(settled.speed, std::sqrt(8.0F * 0.6F / 0.0047F), 0.5);
    CHECK_NEAR(settled.height, 200.0, 0.1);
    CHECK_NEAR(settled.x, 0.0, 0.1);
    CHECK(settled.y > 1500.0F);

    // Speed is traded for height, and back.
    FlightModel climbing;
    climbing.start(cruising());
    const State up = fly(climbing, {0.0F, 0.5F, 0.6F, false}, 3.0F);
    CHECK(up.height > 210.0F && up.speed < 28.0F);
    FlightModel diving;
    diving.start(cruising());
    const State down = fly(diving, {0.0F, -0.5F, 0.6F, false}, 3.0F);
    CHECK(down.height < 190.0F && down.speed > 32.0F);

    // To the right the heading grows, and the plane goes east.
    FlightModel right;
    right.start(cruising());
    const State turned = fly(right, {1.0F, 0.0F, 0.6F, false}, 3.0F);
    CHECK(turned.bank > 40.0F && turned.heading > 40.0F && turned.heading < 180.0F && turned.x > 10.0F);
    FlightModel left;
    left.start(cruising());
    CHECK(fly(left, {-1.0F, 0.0F, 0.6F, false}, 3.0F).heading > 180.0F);

    // Without power it stalls while it climbs, falls, and flies again.
    FlightModel stalling;
    stalling.start(cruising());
    bool stalled   = false;
    bool recovered = false;
    for (int index = 0; index < 60 * 30; ++index) {
        stalling.step({0.0F, stalled ? 0.0F : 0.9F, 0.0F, false}, {}, Step);
        stalled   = stalled || stalling.state().stalled;
        recovered = recovered || (stalled && !stalling.state().stalled);
        CHECK(stalling.state().speed >= 3.0F && stalling.state().speed < 60.0F);
    }
    CHECK(stalled && recovered);
    CHECK(stalling.stallSpeed(true) < stalling.stallSpeed(false));

    Settings glider;
    glider.thrust = 0.0F;
    glider.stalls = false;
    FlightModel gliding(glider);
    gliding.start(cruising());
    const State glided = fly(gliding, {0.0F, -0.2F, 1.0F, false}, 20.0F);
    CHECK(!glided.stalled && glided.height < 200.0F && glided.speed > 10.0F);

    // Wind and rising air move the plane without changing its speed.
    FlightModel windy;
    windy.start(cruising());
    const State blown = fly(windy, {0.0F, 0.0F, 0.6F, false}, 10.0F, {5.0F, 0.0F, 2.0F});
    CHECK_NEAR(blown.x, 50.0, 0.1);
    CHECK_NEAR(blown.height, 220.0, 0.1);
    CHECK_NEAR(blown.climb, 2.0, 0.01);

    std::mt19937 generator(3);
    std::uniform_real_distribution<float> anything(-3.0F, 3.0F);
    FlightModel any;
    any.start(cruising());
    for (int index = 0; index < 200000; ++index) {
        any.step({anything(generator), anything(generator), anything(generator), index % 3 == 0}, {}, Step);
        const State& state = any.state();
        CHECK(std::isfinite(state.x + state.y + state.height) && state.speed >= 3.0F && state.speed < 120.0F &&
              state.heading >= 0.0F && state.heading <= 360.0F && std::abs(state.bank) <= 51.0F);
    }
}

void camera()
{
    Camera view;
    view.place({0, 0, 10}, 0, 0, 0);
    CHECK_NEAR(view.project({0, 100, 10}).position.x, 120.0, 0.01);
    CHECK_NEAR(view.project({0, 100, 10}).position.y, 120.0, 0.01);
    CHECK(view.project({10, 100, 10}).position.x > 130.0F);
    CHECK(view.project({0, 100, 0}).position.y > 130.0F);
    CHECK(!view.project({0, -100, 10}).visible);
    // Looking to the east, the north is on the left.
    view.place({0, 0, 10}, 90, 0, 0);
    CHECK(view.project({100, 10, 10}).position.x < 110.0F);
    // Nose up: the horizon goes down. Banked to the right: it is higher on the right.
    view.place({0, 0, 10}, 0, 10, 0);
    CHECK(view.project({0, 1000, 10}).position.y > 140.0F);
    view.place({0, 0, 10}, 0, 0, 30);
    CHECK(view.project({300, 1000, 10}).position.y < view.project({-300, 1000, 10}).position.y - 20.0F);

    // The ground of each row, compared with the direction of each pixel.
    std::mt19937 generator(5);
    std::uniform_real_distribution<float> degrees(-180.0F, 180.0F);
    for (int round = 0; round < 200; ++round) {
        const float pitch = degrees(generator) / 3.0F;
        const float bank  = round % 10 == 0 ? 0.0F : degrees(generator);
        const float head  = degrees(generator);
        const Point place = {degrees(generator), degrees(generator), 50.0F};
        view.place(place, head, pitch, bank);
        for (int row = 0; row < 240; row += 7) {
            int first = 0;
            int last  = 0;
            view.groundInRow(row, first, last);
            CHECK(first >= 0 && last < 240);
            for (int count = 0; count < 4; ++count) {
                // A point of the ground must be seen inside the range of its row.
                const Point ground = {place.x + degrees(generator) * 3, place.y + degrees(generator) * 3, 0.0F};
                const auto seen    = view.project(ground);
                if (!seen.visible || seen.position.x < 1 || seen.position.x > 238 || seen.position.y < 0 ||
                    seen.position.y >= 240) {
                    continue;
                }
                view.groundInRow(static_cast<int>(seen.position.y), first, last);
                CHECK(first - 1 <= seen.position.x && seen.position.x <= last + 2);
                // Its mirror image in the sky must not.
                const auto sky = view.project({ground.x, ground.y, 100.0F});
                if (sky.visible && sky.position.x > 1 && sky.position.x < 238 && sky.position.y >= 0 &&
                    sky.position.y < 240) {
                    view.groundInRow(static_cast<int>(sky.position.y), first, last);
                    CHECK(sky.position.x <= first + 1 || sky.position.x >= last - 1);
                }
            }
        }
    }

    // Shapes stay close to the screen, and visible ones are not lost.
    int drawn = 0;
    for (int round = 0; round < 50000; ++round) {
        view.place({0, 0, 5}, degrees(generator), degrees(generator) / 3.0F, degrees(generator));
        const float x        = degrees(generator);
        const float y        = degrees(generator);
        const Point shape[4] = {{x, y, 0}, {x + 40, y, 0}, {x + 40, y + 40, 0}, {x, y + 40, 0}};
        const auto polygon   = view.projectShape(shape, 4);
        for (std::size_t index = 0; index < polygon.count; ++index) {
            CHECK(std::abs(polygon.points[index].x - 120) < 130 && std::abs(polygon.points[index].y - 120) < 130);
        }
        const auto middle = view.project({x + 20, y + 20, 0});
        if (middle.visible && std::abs(middle.position.x - 120) < 120 && std::abs(middle.position.y - 120) < 120) {
            CHECK(polygon.count >= 3);
            ++drawn;
        }
    }
    CHECK(drawn > 1000);
}

}  // namespace

int main()
{
    model();
    camera();
    return finish();
}
