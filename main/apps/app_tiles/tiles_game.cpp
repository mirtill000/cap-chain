/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "tiles_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion/motion_input.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int TileSize = 43;
constexpr int TileGap  = 6;
constexpr int FieldX   = (240 - tiles::Size * TileSize - (tiles::Size - 1) * TileGap) / 2;
constexpr int FieldY   = 42;
constexpr int Border   = 5;

// In steps of 10 ms.
constexpr int SlideSteps = 12;
// In g, from the position held at the start.
constexpr float MoveTilt  = 0.30F;
constexpr float LevelTilt = 0.15F;

constexpr std::uint32_t EmptyColor                 = 0xF3E3BF;
constexpr std::array<std::uint32_t, 12> TileColors = {
    0xEFD9A5, 0xEFD9A5, 0xF2C98B, 0xF3B37A, 0xF19C74, 0xEC8377,
    0xE07E98, 0xC584BE, 0x9C8AD3, 0x7599DB, 0x5FAFC6, 0x5DB38F,
};

const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont MediumFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

int placeOf(int cell)
{
    return cell * (TileSize + TileGap);
}

void drawTile(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint8_t power, int size = TileSize)
{
    const std::uint32_t color = TileColors[std::min<std::size_t>(power, TileColors.size() - 1)];
    const int inset           = (TileSize - size) / 2;
    canvas.fillSmoothRoundRect(x + inset, y + inset, size, size, 10, color);
    if (size < TileSize) {
        return;
    }
    const std::string text = std::to_string(1UL << power);
    canvas.setFont(text.size() < 3 ? &LargeFont : (text.size() == 3 ? &MediumFont : &SmallFont));
    canvas.setBaseColor(color);
    canvas.setTextColor(power < 4 ? tiles::Theme.text : 0xFFFFFFU);
    canvas.drawString(text.c_str(), x + TileSize / 2, y + TileSize / 2 + 1);
}

}  // namespace

namespace tiles {

void TilesGame::start()
{
    _board = {};
    _slides.clear();
    _slide_for   = 0;
    _score       = 0;
    _over        = false;
    _level_known = false;
    _ready       = false;
    addTile();
    addTile();
}

bool TilesGame::input(input::KeyEvent event)
{
    // OK pauses.
    return event != input::KeyEvent::OkPressed;
}

void TilesGame::readTilt()
{
    if (!GetHAL().updateImuData()) {
        return;
    }
    const auto& data = GetHAL().getImuData();
    const auto imu =
        motion::toPicture({{data.accelX, data.accelY, data.accelZ}, {}}, GetHAL().getDisplayRotation()).acceleration;
    if (!_level_known) {
        _level_known = true;
        _level_x     = imu.x;
        _level_y     = imu.y;
    }
    // The support force points to the higher side: the tiles slide the other way.
    const float x    = _level_x - imu.x;
    const float y    = _level_y - imu.y;
    const float most = std::max(std::abs(x), std::abs(y));
    const float less = std::min(std::abs(x), std::abs(y));
    if (most < LevelTilt) {
        _ready = true;
    } else if (_ready && most > MoveTilt && less < most * 0.6F) {
        _ready                    = false;
        const Direction direction = std::abs(x) > std::abs(y) ? (x > 0.0F ? Direction::Right : Direction::Left)
                                                              : (y > 0.0F ? Direction::Down : Direction::Up);
        if (!move(direction)) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
            return;
        }
        addTile();
        _over = !canMove();
    }
}

bool TilesGame::move(Direction direction)
{
    const bool horizontal = direction == Direction::Left || direction == Direction::Right;
    const bool backwards  = direction == Direction::Right || direction == Direction::Down;
    // Cells of a line, starting from the side the tiles slide to.
    const auto place = [horizontal, backwards](int line, int index) {
        const int along = backwards ? Size - 1 - index : index;
        return horizontal ? std::pair<int, int>{along, line} : std::pair<int, int>{line, along};
    };

    Board next{};
    std::vector<Slide> slides;
    bool moved = false;
    int joined = 0;
    for (int line = 0; line < Size; ++line) {
        int target    = 0;
        bool can_join = false;
        for (int index = 0; index < Size; ++index) {
            const auto [x, y]        = place(line, index);
            const std::uint8_t power = _board[y][x];
            if (power == 0) {
                continue;
            }
            // A tile made in this move does not join again.
            const auto [last_x, last_y] = place(line, std::max(0, target - 1));
            const bool joins            = can_join && next[last_y][last_x] == power;
            const auto [to_x, to_y]     = place(line, joins ? target - 1 : target);
            next[to_y][to_x]            = static_cast<std::uint8_t>(joins ? power + 1 : power);
            slides.push_back({x, y, to_x, to_y, power});
            moved = moved || x != to_x || y != to_y;
            if (joins) {
                joined += 1 << (power + 1);
                can_join = false;
            } else {
                ++target;
                can_join = true;
            }
        }
    }
    if (!moved) {
        return false;
    }
    _board     = next;
    _slides    = std::move(slides);
    _slide_for = SlideSteps;
    _score += joined;
    audio::play_tone(joined > 0 ? 620 : 380, 0.05F);
    return true;
}

bool TilesGame::canMove() const
{
    for (int y = 0; y < Size; ++y) {
        for (int x = 0; x < Size; ++x) {
            if (_board[y][x] == 0 || (x + 1 < Size && _board[y][x] == _board[y][x + 1]) ||
                (y + 1 < Size && _board[y][x] == _board[y + 1][x])) {
                return true;
            }
        }
    }
    return false;
}

void TilesGame::addTile()
{
    std::vector<std::pair<int, int>> empty;
    for (int y = 0; y < Size; ++y) {
        for (int x = 0; x < Size; ++x) {
            if (_board[y][x] == 0) {
                empty.emplace_back(x, y);
            }
        }
    }
    if (empty.empty()) {
        return;
    }
    const auto [x, y] = empty[game::random(static_cast<std::uint32_t>(empty.size()))];
    _board[y][x]      = game::random(10) == 0 ? 2 : 1;
    _new_x            = x;
    _new_y            = y;
    _redraw           = true;
}

void TilesGame::step()
{
    if (_slide_for > 0) {
        _redraw = --_slide_for == 0;
    }
    if (++_ticks % 2 == 0 && _slide_for == 0) {
        readTilt();
    }
}

void TilesGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    _redraw            = false;
    const int all_size = placeOf(Size) - TileGap + Border * 2;
    canvas.fillSmoothRoundRect(FieldX - Border, FieldY - Border, all_size, all_size, 14, Theme.surface);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    for (int y = 0; y < Size; ++y) {
        for (int x = 0; x < Size; ++x) {
            canvas.fillSmoothRoundRect(FieldX + placeOf(x), FieldY + placeOf(y), TileSize, TileSize, 10, EmptyColor);
        }
    }

    if (_slide_for > 0) {
        const float done = (static_cast<float>(SlideSteps - _slide_for) + progress) / static_cast<float>(SlideSteps);
        const float mix  = 1.0F - (1.0F - done) * (1.0F - done);
        for (const auto& slide : _slides) {
            const auto between = [mix](int from, int to) {
                return static_cast<int>(std::lround(static_cast<float>(placeOf(from)) +
                                                    static_cast<float>(placeOf(to) - placeOf(from)) * mix));
            };
            drawTile(canvas, FieldX + between(slide.from_x, slide.to_x), FieldY + between(slide.from_y, slide.to_y),
                     slide.power);
        }
        drawTile(canvas, FieldX + placeOf(_new_x), FieldY + placeOf(_new_y), _board[_new_y][_new_x],
                 static_cast<int>(done * static_cast<float>(TileSize - 1)));
        return;
    }
    for (int y = 0; y < Size; ++y) {
        for (int x = 0; x < Size; ++x) {
            if (_board[y][x] != 0) {
                drawTile(canvas, FieldX + placeOf(x), FieldY + placeOf(y), _board[y][x]);
            }
        }
    }
}

}  // namespace tiles
