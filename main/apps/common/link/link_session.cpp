/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "link_session.h"

#include <algorithm>
#include <utility>

// A packet: "CP", version, type, game, flags, the number of who sends it, the number of who should take it (0 before it
// is known), sequence, last sequence received. The numbers are little endian.

namespace duo {

namespace {

constexpr std::uint8_t AcceptedFlag = 1;

void put(std::uint8_t* place, std::uint32_t value)
{
    for (int index = 0; index < 4; ++index) {
        place[index] = static_cast<std::uint8_t>(value >> (8 * index));
    }
}

std::uint32_t get(const std::uint8_t* place)
{
    std::uint32_t value = 0;
    for (int index = 0; index < 4; ++index) {
        value |= static_cast<std::uint32_t>(place[index]) << (8 * index);
    }
    return value;
}

// 0 is for nothing.
std::uint8_t after(std::uint8_t sequence)
{
    return sequence == 255 ? 1 : static_cast<std::uint8_t>(sequence + 1);
}

}  // namespace

void Session::start(GameId game, const Self& self, std::vector<Address> known, std::uint32_t now)
{
    *this    = Session{};
    _game    = game;
    _self    = self;
    _known   = std::move(known);
    _state   = State::Searching;
    _sent_at = now - HelloMs;
}

std::optional<Packet> Session::leave()
{
    const bool had_peer = _state == State::Ready;
    _state              = State::Off;
    if (!had_peer) {
        return std::nullopt;
    }
    Packet packet;
    fill(packet, Type::Bye, 0, nullptr);
    return packet;
}

bool Session::known(const Address& address) const
{
    return std::find(_known.begin(), _known.end(), address) != _known.end();
}

std::uint32_t Session::seed() const
{
    std::uint32_t value = (_self.nonce ^ _peer.nonce) * 0x9E3779B1U;
    value ^= value >> 15U;
    return value != 0 ? value : 1;
}

void Session::choose(const Address& from, const std::uint8_t* data, std::size_t size)
{
    _peer          = {};
    _peer.address  = from;
    _peer.nonce    = get(data + 6);
    _peer_accepted = false;
    if (size >= Header + 2) {
        _peer.device = static_cast<Device>(data[Header]);
        _peer.motor  = data[Header + 1] != 0;
    }
    _accepted = known(from);
    _state    = _accepted ? State::Waiting : State::Asking;
    // At once: the other one is waiting.
    _hurry = true;
}

void Session::forget()
{
    _peer          = {};
    _accepted      = false;
    _peer_accepted = false;
    _state         = State::Searching;
}

void Session::accept()
{
    if (_state == State::Asking) {
        _accepted = true;
        _known.push_back(_peer.address);
        _state = State::Waiting;
        _hurry = true;
        if (_peer_accepted) {
            becomeReady();
        }
    }
}

void Session::becomeReady()
{
    _state = State::Ready;
    // The other one may still be waiting for this.
    _hurry = true;
}

void Session::receiveHello(const Address& from, const std::uint8_t* data, std::size_t size, std::uint32_t now)
{
    const std::uint32_t nonce = get(data + 6);
    const std::uint32_t to    = get(data + 10);
    if (_state == State::Ready) {
        if (from == _peer.address) {
            if (nonce == _peer.nonce) {
                _hurry = true;
            } else {
                // It has started again.
                _state = State::Left;
            }
        }
        return;
    }
    if (to != 0 && to != _self.nonce) {
        // It plays with someone else.
        if (_state != State::Searching && from == _peer.address && nonce == _peer.nonce) {
            forget();
        }
        return;
    }
    if (_state == State::Searching || (from == _peer.address && nonce != _peer.nonce)) {
        choose(from, data, size);
    } else if (from != _peer.address) {
        return;
    }
    _heard_at      = now;
    _peer_accepted = to == _self.nonce && (data[5] & AcceptedFlag) != 0;
    if (_accepted && _peer_accepted) {
        becomeReady();
    }
}

void Session::receive(const Address& from, const std::uint8_t* data, std::size_t size, std::uint32_t now)
{
    if (_state == State::Off || _state == State::Left || _state == State::Lost || size < Header ||
        size > MaximumPacket || data[0] != 'C' || data[1] != 'P' || from == _self.address) {
        return;
    }
    if (data[2] != ProtocolVersion) {
        _other_version_at = now;
        return;
    }
    if (data[4] != static_cast<std::uint8_t>(_game) || get(data + 6) == 0) {
        return;
    }
    const auto type = static_cast<Type>(data[3]);
    if (type == Type::Hello) {
        receiveHello(from, data, size, now);
        return;
    }
    if (!_accepted || _state == State::Searching || from != _peer.address || get(data + 6) != _peer.nonce ||
        get(data + 10) != _self.nonce) {
        return;
    }
    _heard_at = now;
    if (type == Type::Bye) {
        _state = State::Left;
        return;
    }
    if (_state != State::Ready) {
        // Only who is ready talks this way.
        becomeReady();
    }
    if (_on_its_way && data[15] == _sequence) {
        _outgoing.pop_front();
        _sequence   = after(_sequence);
        _on_its_way = false;
    }
    if (type == Type::Data) {
        if (data[14] == after(_last_received) && _incoming.size() < QueueLimit) {
            _last_received = data[14];
            _incoming.emplace_back(data + Header, data + size);
        }
        // Also for one that was already here: its answer was lost.
        _hurry = true;
    } else if (type == Type::State) {
        if (!_last_state || static_cast<std::int8_t>(data[14] - *_last_state) > 0) {
            _last_state = data[14];
            _state_in   = Message(data + Header, data + size);
        }
    }
}

void Session::fill(Packet& packet, Type type, std::uint8_t sequence, const Message* payload) const
{
    const bool hello = type == Type::Hello;
    packet.to        = hello ? Everyone : _peer.address;
    auto& data       = packet.data;
    data[0]          = 'C';
    data[1]          = 'P';
    data[2]          = ProtocolVersion;
    data[3]          = static_cast<std::uint8_t>(type);
    data[4]          = static_cast<std::uint8_t>(_game);
    data[5]          = _accepted ? AcceptedFlag : 0;
    put(data.data() + 6, _self.nonce);
    put(data.data() + 10, _peer.nonce);
    data[14]    = sequence;
    data[15]    = _last_received;
    packet.size = Header;
    if (hello) {
        data[Header]     = static_cast<std::uint8_t>(_self.device);
        data[Header + 1] = _self.motor ? 1 : 0;
        packet.size      = Header + 2;
    } else if (payload != nullptr) {
        std::copy(payload->begin(), payload->end(), data.begin() + Header);
        packet.size = Header + payload->size();
    }
}

bool Session::next(Packet& packet, std::uint32_t now)
{
    if (_state == State::Asking || _state == State::Waiting) {
        if (silence(now) >= ForgetMs) {
            forget();
        }
    }
    if (_state == State::Searching || _state == State::Asking || _state == State::Waiting) {
        if (!_hurry && now - _sent_at < HelloMs) {
            return false;
        }
        _hurry   = false;
        _sent_at = now;
        fill(packet, Type::Hello, 0, nullptr);
        return true;
    }
    if (_state != State::Ready) {
        return false;
    }
    if (silence(now) >= LostMs) {
        _state = State::Lost;
        return false;
    }
    // Each packet also answers those that arrived.
    if (!_outgoing.empty() && (!_on_its_way || now - _resent_at >= ResendMs)) {
        _on_its_way = true;
        _resent_at  = now;
        fill(packet, Type::Data, _sequence, &_outgoing.front());
    } else if (_state_out) {
        fill(packet, Type::State, ++_state_sequence, &*_state_out);
        _state_out.reset();
    } else if (_hurry || now - _sent_at >= AliveMs) {
        fill(packet, Type::Alive, 0, nullptr);
    } else {
        return false;
    }
    _hurry   = false;
    _sent_at = now;
    return true;
}

bool Session::send(Message message)
{
    if (_state != State::Ready || _outgoing.size() >= QueueLimit || message.size() > MaximumPayload) {
        return false;
    }
    _outgoing.push_back(std::move(message));
    return true;
}

void Session::sendState(Message message)
{
    if (_state == State::Ready && message.size() <= MaximumPayload) {
        _state_out = std::move(message);
    }
}

std::optional<Message> Session::takeMessage()
{
    if (_incoming.empty()) {
        return std::nullopt;
    }
    Message message = std::move(_incoming.front());
    _incoming.pop_front();
    return message;
}

std::optional<Message> Session::takeState()
{
    return std::exchange(_state_in, std::nullopt);
}

}  // namespace duo
