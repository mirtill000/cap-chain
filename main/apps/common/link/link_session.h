/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

// Two devices that play together: they find each other, ask who holds them, and then talk. The same file is on all of
// them. No dependency on the hardware: whoever owns it sends its packets and gives it those that arrive.
namespace duo {

inline constexpr std::uint8_t ProtocolVersion = 1;

using Address                       = std::array<std::uint8_t, 6>;
inline constexpr Address Everyone   = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
inline constexpr std::size_t Header = 16;
// The limit of the first version of ESP-NOW.
inline constexpr std::size_t MaximumPacket  = 250;
inline constexpr std::size_t MaximumPayload = MaximumPacket - Header;

enum class Device : std::uint8_t {
    Unknown,
    Captain,
    StopWatch,
};

// Never changed, and a new one for each new game: they are in the packets.
enum class GameId : std::uint8_t {
    None,
    Duel,
    SeaBattle,
    RingPong,
    SafeHeist,
    PetVisit,
    Sumo,
    Defuse,
    BlindPilot,
    LiarsDice,
    TugOfWorlds,
    SpyCode,
};

struct Packet {
    Address to{};
    std::array<std::uint8_t, MaximumPacket> data{};
    std::size_t size = 0;
};

using Message = std::vector<std::uint8_t>;

struct Self {
    Address address{};
    Device device = Device::Unknown;
    bool motor    = false;
    // Another one each time, never 0.
    std::uint32_t nonce = 1;
};

struct Peer {
    Address address{};
    Device device       = Device::Unknown;
    bool motor          = false;
    std::uint32_t nonce = 0;
};

class Session {
public:
    enum class State : std::uint8_t {
        Off,
        Searching,
        // The user has to say yes to a device that was never seen.
        Asking,
        // The other one has to say yes.
        Waiting,
        Ready,
        // It went away, or it is silent for too long.
        Left,
        Lost,
    };

    static constexpr std::uint32_t HelloMs = 200;
    // A device that was found and is silent for this time is forgotten.
    static constexpr std::uint32_t ForgetMs = 1500;
    static constexpr std::uint32_t ResendMs = 50;
    static constexpr std::uint32_t AliveMs  = 200;
    static constexpr std::uint32_t LostMs   = 10000;
    static constexpr std::size_t QueueLimit = 16;

    void start(GameId game, const Self& self, std::vector<Address> known, std::uint32_t now);
    // Gives the packet that tells the other one, if there is one. To be sent more than once: nobody answers it.
    std::optional<Packet> leave();

    void receive(const Address& from, const std::uint8_t* data, std::size_t size, std::uint32_t now);
    // To be called until it is false, at each turn of the loop.
    bool next(Packet& packet, std::uint32_t now);
    // The user said yes.
    void accept();

    // Arrives once and in order, also when the radio loses something. False when too many are waiting.
    bool send(Message message);
    // Only the last one counts, and it can be lost: for what is sent again and again.
    void sendState(Message message);
    std::optional<Message> takeMessage();
    std::optional<Message> takeState();

    State state() const
    {
        return _state;
    }
    const Peer& peer() const
    {
        return _peer;
    }
    // One of the two, always the same one.
    bool host() const
    {
        return _self.address < _peer.address;
    }
    // Equal on both.
    std::uint32_t seed() const;
    // Milliseconds since the last packet of the other one.
    std::uint32_t silence(std::uint32_t now) const
    {
        return now - _heard_at;
    }
    // Someone nearby has a firmware that does not speak this version.
    bool oldVersionNearby(std::uint32_t now) const
    {
        return _other_version_at && now - *_other_version_at < ForgetMs;
    }

private:
    enum class Type : std::uint8_t { Hello, Data, State, Alive, Bye };

    bool known(const Address& address) const;
    void choose(const Address& from, const std::uint8_t* data, std::size_t size);
    void forget();
    void becomeReady();
    void receiveHello(const Address& from, const std::uint8_t* data, std::size_t size, std::uint32_t now);
    void fill(Packet& packet, Type type, std::uint8_t sequence, const Message* payload) const;

    State _state = State::Off;
    GameId _game = GameId::None;
    Self _self;
    Peer _peer;
    std::vector<Address> _known;
    bool _accepted          = false;
    bool _peer_accepted     = false;
    std::uint32_t _heard_at = 0;
    std::uint32_t _sent_at  = 0;
    bool _hurry             = false;
    std::optional<std::uint32_t> _other_version_at;

    // Those that wait for an answer: the first one is on its way.
    std::deque<Message> _outgoing;
    std::uint8_t _sequence      = 1;
    std::uint32_t _resent_at    = 0;
    bool _on_its_way            = false;
    std::uint8_t _last_received = 0;
    std::deque<Message> _incoming;

    std::optional<Message> _state_out;
    std::uint8_t _state_sequence = 0;
    std::optional<Message> _state_in;
    std::optional<std::uint8_t> _last_state;
};

}  // namespace duo
