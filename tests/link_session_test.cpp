/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"
#include "duo_radio.h"

using duo::Message;
using duo::Session;
using State = Session::State;

namespace {

void testMeeting()
{
    // The first time both have to say yes.
    Radio radio;
    radio.start(0, false, 11);
    radio.step(500);
    CHECK(radio.sessions[0].state() == State::Searching);
    radio.start(1, false, 22);
    radio.step(400);
    CHECK(radio.sessions[0].state() == State::Asking && radio.sessions[1].state() == State::Asking);
    CHECK(radio.sessions[0].peer().device == duo::Device::StopWatch && radio.sessions[0].peer().motor);
    radio.step(5000);
    CHECK(radio.sessions[0].state() == State::Asking);
    radio.sessions[0].accept();
    radio.step(100);
    CHECK(radio.sessions[0].state() == State::Waiting && radio.sessions[1].state() == State::Asking);
    CHECK(!radio.sessions[0].send({1}));
    radio.sessions[1].accept();
    radio.step(100);
    CHECK(radio.ready());
    CHECK(radio.sessions[0].host() && !radio.sessions[1].host());
    CHECK(radio.sessions[0].seed() == radio.sessions[1].seed());

    // One that is known does not ask.
    Radio again;
    again.start(0, true, 11);
    again.start(1, true, 22);
    again.step(300);
    CHECK(again.ready());
    // Another game does not answer.
    Radio other;
    other.start(0, true, 11);
    other.start(1, true, 22, duo::GameId::SeaBattle);
    other.step(1000);
    CHECK(other.sessions[0].state() == State::Searching && other.sessions[1].state() == State::Searching);
}

void testLoss()
{
    for (const int loss : {0, 20, 50}) {
        Radio radio;
        radio.loss    = loss;
        radio.slowest = 40;
        radio.start(0, true, 77);
        radio.start(1, true, 88);
        for (int count = 0; count < 200 && !radio.ready(); ++count) {
            radio.step(50);
        }
        CHECK(radio.ready());
        // 400 messages each way, all of them, once and in order.
        int sent[2] = {}, received[2] = {};
        int last_state = 0;
        for (int turn = 0; turn < 400000 && (received[0] < 400 || received[1] < 400); ++turn) {
            for (int side = 0; side < 2; ++side) {
                if (sent[side] < 400 && radio.sessions[side].send({static_cast<std::uint8_t>(sent[side] % 251), 9})) {
                    ++sent[side];
                }
                while (const auto message = radio.sessions[side].takeMessage()) {
                    CHECK(message->size() == 2 && message->front() == received[side] % 251);
                    ++received[side];
                }
            }
            radio.sessions[0].sendState(
                {static_cast<std::uint8_t>(turn / 100 % 256), static_cast<std::uint8_t>(turn / 25600)});
            if (const auto state = radio.sessions[1].takeState()) {
                // Never one that is older than the last.
                const int number = (*state)[0] + (*state)[1] * 256;
                CHECK(number >= last_state);
                last_state = number;
            }
            radio.step();
        }
        CHECK(received[0] == 400 && received[1] == 400 && last_state > 0);
        CHECK(radio.ready());
    }
}

void testLeaving()
{
    Radio radio;
    radio.start(0, true, 1);
    radio.start(1, true, 2);
    radio.step(300);
    const auto bye = radio.sessions[0].leave();
    CHECK(bye.has_value());
    radio.put(0, *bye);
    radio.step(10);
    CHECK(radio.sessions[1].state() == State::Left && radio.sessions[0].state() == State::Off);

    // The radio stops, then comes back in time, then not.
    Radio cut;
    cut.start(0, true, 1);
    cut.start(1, true, 2);
    cut.step(300);
    cut.cut = true;
    cut.step(6000);
    CHECK(cut.ready() && cut.sessions[0].silence(cut.now) >= 5900);
    cut.sessions[0].send({42});
    cut.cut = false;
    cut.step(300);
    const auto message = cut.sessions[1].takeMessage();
    CHECK(cut.ready() && cut.sessions[0].silence(cut.now) < 300 && message && message->front() == 42);
    cut.cut = true;
    cut.step(Session::LostMs + 300);
    CHECK(cut.sessions[0].state() == State::Lost && cut.sessions[1].state() == State::Lost);

    // The other one restarted: it is another meeting.
    Radio restarted;
    restarted.start(0, true, 1);
    restarted.start(1, true, 2);
    restarted.step(300);
    restarted.start(1, true, 3);
    restarted.step(300);
    CHECK(restarted.sessions[0].state() == State::Left);

    // Found, then gone before the yes.
    Radio gone;
    gone.start(0, false, 1);
    gone.start(1, true, 2);
    gone.step(300);
    CHECK(gone.sessions[0].state() == State::Asking);
    gone.cut = true;
    gone.step(Session::ForgetMs + 300);
    CHECK(gone.sessions[0].state() == State::Searching);
}

void testDamage()
{
    std::mt19937 random(3);
    Radio radio;
    radio.start(0, false, 5);
    radio.start(1, true, 6);
    std::uint8_t data[300] = {};
    for (int count = 0; count < 200000; ++count) {
        const std::size_t size = random() % sizeof(data);
        for (std::size_t index = 0; index < size; ++index) {
            data[index] = static_cast<std::uint8_t>(random());
        }
        if (random() % 2U == 0 && size >= 6) {
            data[0] = 'C';
            data[1] = 'P';
            data[2] = 1;
            data[3] = static_cast<std::uint8_t>(random() % 6U);
            data[4] = 1;
        }
        radio.sessions[0].receive({9, 9, 9, 9, 9, static_cast<std::uint8_t>(random() % 3U)}, data, size, radio.now);
        if (count % 1000 == 0) {
            radio.step();
        }
    }
    // A stranger never becomes a partner without a yes.
    CHECK(radio.sessions[0].state() != State::Ready);
    // With another version it can be told.
    const std::uint8_t newer[16] = {'C', 'P', 2};
    Radio old;
    old.start(0, true, 1);
    old.sessions[0].receive(Radio::address(1), newer, sizeof(newer), old.now);
    CHECK(old.sessions[0].oldVersionNearby(old.now) && !old.sessions[0].oldVersionNearby(old.now + 5000));
    // A third device does not come between two that play.
    Radio pair;
    pair.start(0, true, 1);
    pair.start(1, true, 2);
    pair.step(300);
    duo::Session third;
    duo::Self self;
    self.address = {7, 7, 7, 7, 7, 7};
    self.nonce   = 9;
    third.start(duo::GameId::Duel, self, {Radio::address(0)}, pair.now);
    duo::Packet packet;
    CHECK(third.next(packet, pair.now));
    pair.sessions[0].receive(self.address, packet.data.data(), packet.size, pair.now);
    CHECK(pair.ready() && pair.sessions[0].peer().nonce == 2);
}

}  // namespace

int main()
{
    testMeeting();
    testLoss();
    testLeaving();
    testDamage();
    return finish();
}
