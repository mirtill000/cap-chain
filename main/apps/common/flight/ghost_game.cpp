/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ghost_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/gfx/smooth_shapes.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/text_file/text_file.h>
#include <assets/assets.h>
#include <cmath>
#include <string>

using motion_game::drawDot;
using motion_game::write;

namespace flight {

namespace {

constexpr int Middle = 120;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ScoreFont{&font_noto_sans_semibold_32};

common::TextFile fileOf(const char* name)
{
    return {"ghosts", name, Track::Bytes};
}

}  // namespace

void drawGhost(lgfx::LGFX_Sprite& canvas, const Projection& seen, float bank, float wings)
{
    constexpr float Nearest       = 3.0F;
    constexpr std::uint32_t Edge  = 0x8FA3BD;
    constexpr std::uint32_t Sheet = 0xEFF5FB;
    if (!seen.visible || seen.distance < Nearest ||
        !motion_game::shows(seen.position.x, seen.position.y, seen.scale * wings)) {
        return;
    }
    // Also far away it is more than a dot.
    const float half   = std::clamp(seen.scale * wings / 2.0F, 7.0F, 60.0F);
    const float sine   = std::sin(bank * 0.0174533F) * half;
    const float cosine = std::cos(bank * 0.0174533F) * half;
    const auto line    = [&](float x1, float y1, float x2, float y2, float radius, std::uint32_t color) {
        const auto x = [&](float across, float up) {
            return std::lround(seen.position.x + across * cosine + up * sine);
        };
        const auto y = [&](float across, float up) {
            return std::lround(seen.position.y + across * sine - up * cosine);
        };
        gfx::drawWideLine(canvas, static_cast<int>(x(x1, y1)), static_cast<int>(y(x1, y1)), static_cast<int>(x(x2, y2)),
                             static_cast<int>(y(x2, y2)), radius, color);
    };
    for (const bool outline : {true, false}) {
        const float radius = std::max(1.0F, half * 0.05F) + (outline ? std::max(0.8F, half * 0.045F) : 0.0F);
        const auto color   = outline ? Edge : Sheet;
        line(0.0F, 0.0F, -1.0F, 0.16F, radius, color);
        line(0.0F, 0.0F, 1.0F, 0.16F, radius, color);
        line(0.0F, 0.05F, 0.0F, 0.38F, radius, color);
        line(-0.25F, 0.38F, 0.25F, 0.38F, radius, color);
        drawDot(canvas, seen.position.x, seen.position.y, radius * 2.0F + 0.5F, color);
    }
}

GhostGame::GhostGame(const char* name, const motion_game::Theme& theme, float unit)
    : _name(name), _theme(theme), _now(unit), _best(std::make_shared<Track>(unit))
{
    const auto read = std::make_shared<Track>(unit);
    _worker.post([read, name] { return read->load(common::loadTextFile(fileOf(name))); },
                 [this, read](bool success) {
                     // Unless a flight has already taken its place.
                     if (success && _best->empty()) {
                         _best->swap(*read);
                     }
                 });
}

std::uint32_t GhostGame::beginFlight(std::uint32_t seed)
{
    _flying_race = _racing && !_best->empty();
    _seconds     = 0.0F;
    _kept        = false;
    _now.start(_flying_race ? _best->seed() : seed);
    return _now.seed();
}

void GhostGame::follow(const TrackPoint& point)
{
    _now.add(point, motion_game::StepSeconds);
    _seconds += motion_game::StepSeconds;
}

std::optional<TrackPoint> GhostGame::ghost() const
{
    return _flying_race ? _best->at(_seconds) : std::nullopt;
}

void GhostGame::save()
{
    if (_kept || !over()) {
        return;
    }
    _kept = true;
    _now.finish(score());
    if (_now.empty() || score() <= 0 || (!_best->empty() && score() <= _best->score())) {
        return;
    }
    _best->swap(_now);
    // The picture under the result still shows the old one: not beside it.
    _flying_race = false;
    _worker.post([text = _best->save(), name = _name] { return common::saveTextFile(fileOf(name), text); });
}

/* --------------------------------- Drawing -------------------------------- */

void GhostGame::drawTitlePage(lgfx::LGFX_Sprite& canvas, int)
{
    canvas.fillScreen(_theme.background);
    // Two planes, one after the other.
    const auto plane = [&canvas](float x, float y, std::uint32_t color, std::uint32_t edge) {
        const auto at = [&](float ahead, float up) -> motion_game::Point {
            return {static_cast<int>(x + ahead * 0.96F + up * 0.26F),
                    static_cast<int>(y - up * 0.96F + ahead * -0.26F)};
        };
        const auto nose = at(34.0F, 0.0F);
        const auto wing = at(-28.0F, 17.0F);
        const auto fold = at(-16.0F, 0.0F);
        const auto keel = at(-24.0F, -16.0F);
        canvas.fillTriangle(nose.x, nose.y, fold.x, fold.y, keel.x, keel.y, edge);
        canvas.fillTriangle(nose.x, nose.y, wing.x, wing.y, fold.x, fold.y, color);
    };
    gfx::fillSmoothRoundRect(canvas, 40, 14, 160, 106, 26, _theme.surface);
    plane(96.0F, 78.0F, _theme.background, _theme.background);
    plane(138.0F, 60.0F, _theme.accent, _theme.text);
    write(canvas, "Race your ghost", Middle, 142, TitleFont, _theme.text, _theme.background);
    write(canvas, scoreText(_best->score()).c_str(), Middle, 174, ScoreFont, _theme.accent, _theme.background);
    write(canvas, "OK for the same sky", Middle, 208, SmallFont, _theme.secondary, _theme.background);
    canvas.fillTriangle(18, 66, 18, 90, 6, 78, _theme.accent);
}

void GhostGame::drawGap(lgfx::LGFX_Sprite& canvas, int x, int y) const
{
    const auto then = ghost();
    if (!then) {
        return;
    }
    const int gap          = score() - then->score;
    const std::string text = (gap > 0 ? "+" : "") + std::to_string(gap);
    const auto color       = gap >= 0 ? 0x3FA66BU : 0xD9485AU;
    gfx::fillSmoothRoundRect(canvas, x - 27, y - 12, 54, 24, 12, color);
    write(canvas, text.c_str(), x, y, SmallFont, 0xFFFFFFU, color);
}

}  // namespace flight
