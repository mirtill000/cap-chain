/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "spy_rules.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace spy_code {

namespace {

constexpr std::uint8_t CodeNews = 1;
constexpr std::uint8_t TryNews  = 2;

bool valid(const Code& code)
{
    return std::all_of(code.begin(), code.end(), [](std::uint8_t number) { return number >= 1 && number <= Numbers; });
}

}  // namespace

Answer compare(const Code& secret, const Code& guess)
{
    Answer answer;
    int common = 0;
    for (std::uint8_t number = 1; number <= Numbers; ++number) {
        common += static_cast<int>(
            std::min(std::count(secret.begin(), secret.end(), number), std::count(guess.begin(), guess.end(), number)));
    }
    for (std::size_t place = 0; place < Places; ++place) {
        answer.right += secret[place] == guess[place] ? 1 : 0;
    }
    answer.elsewhere = common - answer.right;
    return answer;
}

void Rules::start()
{
    *this  = Rules{};
    _phase = Phase::Hiding;
}

std::size_t Rules::left(const Side& side, const Side& other)
{
    const std::size_t limit = other.opened() ? other.count : MostTries;
    return side.opened() || side.count >= limit ? 0 : limit - side.count;
}

float Rules::timeLeft() const
{
    const float whole = _phase == Phase::Hiding ? HideSeconds : TrySeconds;
    return std::clamp(1.0F - _clock / whole, 0.0F, 1.0F);
}

std::uint8_t Rules::settle()
{
    if (_phase != Phase::Trying && _phase != Phase::Done) {
        return 0;
    }
    if (left(_mine, _their) > 0) {
        return 0;
    }
    _phase = Phase::Done;
    if (left(_their, _mine) > 0) {
        return 0;
    }
    _phase = Phase::Shown;
    return Finished;
}

std::uint8_t Rules::enter(const Code& code)
{
    if (!valid(code)) {
        return 0;
    }
    if (_phase == Phase::Hiding) {
        _secret = code;
        _clock  = 0.0F;
        _news.push_back({CodeNews, code[0], code[1], code[2], code[3]});
        _phase = _their_hidden ? Phase::Trying : Phase::Waiting;
        return static_cast<std::uint8_t>(Hidden | (_their_hidden ? Begun : 0));
    }
    if (_phase != Phase::Trying) {
        return 0;
    }
    _mine.time += static_cast<std::uint32_t>(std::lround(std::min(_clock, TrySeconds) * 10.0F));
    _clock = 0.0F;

    _mine.tries[_mine.count++] = {code, compare(_their_secret, code)};
    _news.push_back({TryNews, static_cast<std::uint8_t>(_mine.count), code[0], code[1], code[2], code[3],
                     static_cast<std::uint8_t>(_mine.time >> 8U), static_cast<std::uint8_t>(_mine.time)});
    return static_cast<std::uint8_t>(Tried | (_mine.opened() ? IOpened : 0) | settle());
}

std::uint8_t Rules::step(const Code& dial, float seconds)
{
    if (_phase != Phase::Hiding && _phase != Phase::Trying) {
        return 0;
    }
    _clock += seconds;
    return _clock >= (_phase == Phase::Hiding ? HideSeconds : TrySeconds) ? enter(dial) : std::uint8_t{0};
}

void Rules::finish()
{
    if (_phase == Phase::Shown) {
        _phase = Phase::Over;
    }
}

End Rules::end() const
{
    if (_phase != Phase::Shown && _phase != Phase::Over) {
        return End::None;
    }
    const bool mine  = _mine.opened();
    const bool their = _their.opened();
    if (mine != their) {
        return mine ? End::Won : End::Lost;
    }
    if (!mine) {
        return End::Draw;
    }
    if (_mine.count != _their.count) {
        return _mine.count < _their.count ? End::Won : End::Lost;
    }
    return _mine.time == _their.time ? End::Draw : (_mine.time < _their.time ? End::Won : End::Lost);
}

std::optional<Bytes> Rules::takeNews()
{
    if (_news.empty()) {
        return std::nullopt;
    }
    Bytes news = std::move(_news.front());
    _news.pop_front();
    return news;
}

std::uint8_t Rules::receive(const Bytes& news)
{
    if (news.size() == Places + 1 && news[0] == CodeNews) {
        const Code code = {news[1], news[2], news[3], news[4]};
        if (_their_hidden || !valid(code)) {
            return 0;
        }
        _their_secret = code;
        _their_hidden = true;
        if (_phase != Phase::Waiting) {
            return 0;
        }
        _phase = Phase::Trying;
        _clock = 0.0F;
        return Begun;
    }
    if (news.size() == Places + 4 && news[0] == TryNews) {
        const Code code = {news[2], news[3], news[4], news[5]};
        const bool open = _phase == Phase::Trying || _phase == Phase::Done;
        if (!open || _their.opened() || _their.count >= MostTries || news[1] != _their.count + 1 || !valid(code)) {
            return 0;
        }
        _their.tries[_their.count++] = {code, compare(_secret, code)};
        _their.time                  = static_cast<std::uint32_t>(news[6]) << 8U | news[7];
        return static_cast<std::uint8_t>(TheyTried | (_their.opened() ? TheyOpened : 0) | settle());
    }
    return 0;
}

}  // namespace spy_code
