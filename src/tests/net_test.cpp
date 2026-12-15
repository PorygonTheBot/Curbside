// Headless checks for LAN multiplayer (issue #6): wire codec, fuzzing,
// interpolation, the session state machine over a lossy in-memory network,
// real loopback UDP, and the game-side hooks (spawn, clock, rendering,
// events) with no GPU or display.

#include "tests/net_test.h"

#include <chrono>
#include <cmath>
#include <map>
#include <random>
#include <thread>

#include "game/game.h"
#include "net/net.h"
#include "net/node.h"
#include "net/udp.h"
#include "physics/ragdoll.h"
#include "world/terrain.h"

namespace {

using namespace net;

// ------------------------------------------------------------ fake network

struct FakeNet;

struct FakeSocket final : Socket {
    FakeNet* net = nullptr;
    Address self;
    std::deque<std::pair<vector<uint8_t>, Address>> inbox;
    bool send(const vector<uint8_t>& bytes, Address to) override;
    bool broadcast(const vector<uint8_t>& bytes, uint16_t port) override;
    bool recv(vector<uint8_t>& bytes, Address& from) override {
        if (inbox.empty()) return false;
        bytes = inbox.front().first;
        from = inbox.front().second;
        inbox.pop_front();
        return true;
    }
    uint16_t localPort() const override { return self.port; }
};

struct FakeNet {
    vector<FakeSocket*> sockets;
    std::mt19937 rng{1234};
    float loss = 0;  // fraction of datagrams dropped
    bool dropAll = false;
    int sent = 0, dropped = 0;
    bool lose() {
        if (dropAll) return true;
        return loss > 0 && std::uniform_real_distribution<float>(0, 1)(rng) < loss;
    }
    void deliver(const vector<uint8_t>& bytes, Address from, Address to) {
        sent++;
        if (lose()) {
            dropped++;
            return;
        }
        for (auto* s : sockets) {
            bool loop = to.ip == kLoopback && s->self.ip == from.ip;  // same "machine"
            if (s->self.port == to.port && (s->self.ip == to.ip || loop)) {
                Address src = loop ? Address{kLoopback, from.port} : from;
                s->inbox.push_back({bytes, src});
            }
        }
    }
};

bool FakeSocket::send(const vector<uint8_t>& bytes, Address to) {
    net->deliver(bytes, self, to);
    return true;
}

bool FakeSocket::broadcast(const vector<uint8_t>& bytes, uint16_t port) {
    for (auto* s : net->sockets)
        if (s->self.port == port && s != this) net->deliver(bytes, self, s->self);
    return true;
}

Address lanIp(int host, uint16_t port) { return {0xc0a80000u | uint32_t(host), port}; }  // 192.168.0.x

FakeSocket* attach(FakeNet& n, std::vector<std::unique_ptr<FakeSocket>>& keep, Address at) {
    keep.push_back(std::make_unique<FakeSocket>());
    keep.back()->net = &n;
    keep.back()->self = at;
    n.sockets.push_back(keep.back().get());
    return keep.back().get();
}

Avatar moving(float x, float z, uint8_t travel = 0) {
    Avatar a;
    a.p = {x, 0, z};
    a.yaw = .4f;
    a.speed = 6;
    a.travel = travel;
    return a;
}

bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

// Step every node in lockstep at 60 Hz.
void run(vector<Node*> nodes, vector<Avatar*> who, float& t, float seconds, float clock = 8.f) {
    for (int i = 0; i < int(seconds * 60); i++) {
        t += 1.f / 60;
        for (size_t k = 0; k < nodes.size(); k++) nodes[k]->update(t, *who[k], clock);
    }
}

}  // namespace

void netChecks(const std::function<void(bool, const char*)>& verify) {
    // ---------------------------------------------------------------- codec
    {
        Message m;
        m.type = MSG_STATE;
        m.from = 1;
        m.seq = 77;
        m.slot = 3;
        m.clockHour = 21.5f;
        m.name = "JUNE";
        Avatar& a = m.avatar;
        a = moving(-341.25f, 1207.5f, MOTO);
        a.p.y = 4.75f;
        a.pitch = .3f;
        a.lean = -.2f;
        a.spin = 3.1f;
        a.flip = -1.5f;
        a.bar = .7f;
        a.steer = .1f;
        a.tuck = .6f;
        a.air = .4f;
        a.grind = 1;
        a.pedal = 5.5f;
        a.wheel = 2.25f;
        a.vehicleType = CRUISER;
        a.bike = 2;
        a.flags = AV_BRAKING | AV_RAGDOLL;
        a.paint = 2;
        for (int i = 0; i < kJoints; i++) a.bones[size_t(i)] = a.p + V(.1f * i, 1.f - .05f * i, -.03f * i);
        auto bytes = encode(m);
        Message d;
        bool ok = decode(bytes.data(), bytes.size(), d);
        bool same = ok && d.type == MSG_STATE && d.from == 1 && d.seq == 77 && d.slot == 3 && d.clockHour == 21.5f &&
                    d.name == "JUNE" && d.avatar.p.x == a.p.x && d.avatar.p.z == a.p.z && d.avatar.spin == a.spin &&
                    d.avatar.flip == a.flip && d.avatar.bar == a.bar && d.avatar.travel == MOTO &&
                    d.avatar.vehicleType == CRUISER && d.avatar.bike == 2 && d.avatar.flags == a.flags && d.avatar.paint == 2;
        float boneErr = 0;
        for (int i = 0; ok && i < kJoints; i++) boneErr = max(boneErr, len(d.avatar.bones[size_t(i)] - a.bones[size_t(i)]));
        verify(same && boneErr < .006f, "LAN state packet round-trips pose, tricks, ride, paint and ragdoll");
        verify(bytes.size() < 200, "LAN state packet with a full ragdoll stays under 200 bytes");

        int rejected = 0;
        for (size_t n = 0; n < bytes.size(); n++) rejected += !decode(bytes.data(), n, d);
        auto longer = bytes;
        longer.push_back(0);
        rejected += !decode(longer.data(), longer.size(), d);
        verify(rejected == int(bytes.size()) + 1, "LAN decoder rejects every truncated or padded packet");

        Message bad = m;
        bad.avatar.p.x = NAN;
        auto nanBytes = encode(bad);
        bad = m;
        bad.avatar.travel = 9;
        auto travelBytes = encode(bad);
        bad = m;
        bad.slot = 9;
        auto slotBytes = encode(bad);
        bad = m;
        bad.clockHour = 24.5f;
        auto clockBytes = encode(bad);
        auto magic = bytes;
        magic[0] = 'X';
        auto version = bytes;
        version[2] = kProtocol + 1;
        verify(!decode(nanBytes.data(), nanBytes.size(), d) && !decode(travelBytes.data(), travelBytes.size(), d) &&
                   !decode(slotBytes.data(), slotBytes.size(), d) && !decode(clockBytes.data(), clockBytes.size(), d) &&
                   !decode(magic.data(), magic.size(), d) && !decode(version.data(), version.size(), d),
               "LAN decoder rejects NaN, bad ride, bad seat, bad clock, bad magic and other versions");
        // Passenger seat validation (#28): seat without the flag, flag
        // without a driver slot, and a seat on the wrong travel all fail.
        Message seatBad = m;
        seatBad.avatar.seat = 2;
        auto seatNoFlag = encode(seatBad);
        seatBad = m;
        seatBad.avatar.flags |= AV_PASSENGER;
        auto flagNoSeat = encode(seatBad);
        seatBad = m;
        seatBad.avatar.flags |= AV_PASSENGER;
        seatBad.avatar.seat = 1;
        seatBad.avatar.travel = BMX;
        auto wrongTravel = encode(seatBad);
        seatBad = m;
        seatBad.avatar.flags |= AV_PASSENGER;
        seatBad.avatar.seat = 9;
        auto badDriver = encode(seatBad);
        verify(!decode(seatNoFlag.data(), seatNoFlag.size(), d) && !decode(flagNoSeat.data(), flagNoSeat.size(), d) &&
                   !decode(wrongTravel.data(), wrongTravel.size(), d) && !decode(badDriver.data(), badDriver.size(), d),
               "LAN decoder rejects inconsistent passenger seat fields");
    }
    {
        // Golden bytes: every platform and compiler must put exactly these
        // bytes on the wire, or Windows, Linux and macOS can't play together.
        Message m;
        m.type = MSG_STATE;
        m.from = 1;
        m.seq = 0x01020304;
        m.slot = 2;
        m.clockHour = 13.5f;
        m.name = "Ana";
        m.avatar.p = {-1.5f, 2.25f, 1024.f};
        m.avatar.yaw = .5f;
        m.avatar.speed = -3;
        m.avatar.travel = MOTO;
        m.avatar.vehicleType = SPORTBIKE;
        m.avatar.bike = 1;
        m.avatar.flags = AV_BRAKING;
        m.avatar.paint = 3;
        const uint8_t golden[] = {
            0x43, 0x42, 0x04, 0x01, 0x01, 0x04, 0x03, 0x02, 0x01, 0x02, 0x00, 0x00, 0x58, 0x41, 0x03, 0x41,
            0x6e, 0x61, 0x00, 0x00, 0xc0, 0xbf, 0x00, 0x00, 0x10, 0x40, 0x00, 0x00, 0x80, 0x44, 0x00, 0x00,
            0x00, 0x3f, 0x00, 0x00, 0x40, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x04, 0x07, 0x01, 0x02, 0x03, 0x00};
        auto bytes = encode(m);
        verify(bytes == vector<uint8_t>(golden, golden + sizeof golden),
               "LAN wire format is byte-identical on every platform (golden packet)");
    }
    {
        // Every message type survives a round trip.
        bool all = true;
        auto trip = [&](Message m, auto check) {
            auto b = encode(m);
            Message d;
            all = all && decode(b.data(), b.size(), d) && d.type == m.type && check(d);
        };
        Message m;
        m.type = MSG_HELLO;
        m.nonce = 0xdeadbeef;
        m.name = "  ANA\x01";
        trip(m, [](const Message& d) { return d.nonce == 0xdeadbeef && d.name == "ANA"; });
        m = {};
        m.type = MSG_WELCOME;
        m.nonce = 5;
        m.slot = 4;
        m.clockHour = 6.25f;
        m.name = "HOST";
        m.avatar = moving(10, 20);
        trip(m, [](const Message& d) { return d.slot == 4 && d.clockHour == 6.25f && d.avatar.p.z == 20; });
        m = {};
        m.type = MSG_REJECT;
        m.nonce = 9;
        m.reason = REJECT_FULL;
        trip(m, [](const Message& d) { return d.reason == REJECT_FULL && d.nonce == 9; });
        m = {};
        m.type = MSG_EVENT;
        m.seq = 12;
        m.event.kind = EV_TRICK;
        m.event.origin = 2;
        m.event.value = 1040;
        m.event.extra = -3;
        m.event.at = {1, 2, 3};
        m.event.text = "BACKFLIP 360";
        trip(m, [](const Message& d) {
            return d.seq == 12 && d.event.kind == EV_TRICK && d.event.origin == 2 && d.event.value == 1040 &&
                   d.event.extra == -3 && d.event.at.y == 2 && d.event.text == "BACKFLIP 360";
        });
        m = {};
        m.type = MSG_ACK;
        m.seq = 99;
        trip(m, [](const Message& d) { return d.seq == 99; });
        m = {};
        m.type = MSG_BYE;
        trip(m, [](const Message&) { return true; });
        m = {};
        m.type = MSG_DISCOVER;
        m.nonce = 3;
        trip(m, [](const Message& d) { return d.nonce == 3; });
        m = {};
        m.type = MSG_BEACON;
        m.nonce = 3;
        m.seq = 44;
        m.players = 5;
        m.clockHour = 23.f;
        m.name = "LOFT";
        trip(m, [](const Message& d) { return d.seq == 44 && d.players == 5 && d.name == "LOFT"; });
        // A HELLO from a future build still decodes, so the host can say why not.
        m = {};
        m.type = MSG_HELLO;
        m.version = kProtocol + 3;
        m.nonce = 1;
        auto b = encode(m);
        Message d;
        all = all && decode(b.data(), b.size(), d) && d.version == kProtocol + 3;
        verify(all, "LAN codec round-trips every message type; HELLO is readable across versions");
    }
    {
        // Fuzz: random bytes and bit-flipped valid packets never crash and
        // anything accepted is within bounds.
        std::mt19937 rng(99);
        int accepted = 0;
        bool sane = true;
        Message base;
        base.type = MSG_STATE;
        base.slot = 2;
        base.avatar = moving(5, 5);
        auto valid = encode(base);
        for (int i = 0; i < 40000; i++) {
            vector<uint8_t> buf;
            if (i % 2) {
                buf = valid;
                for (int k = 0; k < 3; k++) buf[rng() % buf.size()] ^= uint8_t(1u << (rng() % 8));
            } else {
                buf.resize(rng() % 160);
                for (auto& c : buf) c = uint8_t(rng());
                if (buf.size() > 2 && (rng() % 4 == 0)) buf[0] = 'C', buf[1] = 'B';
            }
            Message d;
            if (decode(buf.data(), buf.size(), d)) {
                accepted++;
                if (d.type == MSG_STATE)
                    sane = sane && std::isfinite(d.avatar.p.x) && d.avatar.travel <= MOTO && d.slot >= 1 &&
                           d.slot <= kMaxPlayers && d.clockHour >= 0 && d.clockHour < 24;
            }
        }
        verify(sane, "LAN decoder survives 40k fuzzed packets and only accepts in-range data");
    }
    {
        Address a;
        bool ok = parseAddress("192.168.0.86", kPort, a) && a.ip == 0xc0a80056 && a.port == kPort &&
                  parseAddress("10.0.0.2:5000", kPort, a) && a.port == 5000 && !parseAddress("192.168.0", kPort, a) &&
                  !parseAddress("192.168.0.256", kPort, a) && !parseAddress("1.2.3.4:", kPort, a) &&
                  !parseAddress("1.2.3.4:70000", kPort, a) && !parseAddress("a.b.c.d", kPort, a) &&
                  !parseAddress("", kPort, a) && toString({0xc0a80056, 47666}) == "192.168.0.86:47666";
        verify(ok, "LAN address entry accepts IPv4[:port] and rejects malformed input");
    }
    {
        Blend b;
        Avatar a0 = moving(0, 0), a1 = moving(1, 0);
        b.push(1, a0, 10.f);
        b.push(2, a1, 10.05f);
        Avatar out;
        b.sample(10.075f, out);
        bool mid = near(out.p.x, .5f, .02f);
        bool stale = !b.push(2, moving(9, 9), 10.06f) && !b.push(1, moving(9, 9), 10.06f);
        // Landing resets spin to zero: never blend backwards through 2*PI.
        Blend c;
        Avatar s0 = moving(0, 0), s1 = moving(.2f, 0);
        s0.spin = 6.1f;
        s1.spin = 0;
        c.push(1, s0, 0);
        c.push(2, s1, .05f);
        c.sample(.075f, out);
        bool snap = out.spin == 0;
        // A respawn far away snaps instead of sliding across the city.
        Blend tp;
        tp.push(1, moving(0, 0), 0);
        tp.push(2, moving(500, 0), .05f);
        tp.sample(.075f, out);
        verify(mid && stale && snap && out.p.x == 500, "LAN interpolation blends, drops stale snapshots, snaps resets");
    }
    {
        // Player pushout + seat offsets (#28): pure helpers, no sim.
        Body2 a{{0, 0, 0}, .45f, 0, 0}, b{{.4f, 0, 0}, .45f, 0, 0};
        bool moved = pushApart(a, b);
        bool resolved = moved && len((a.p - b.p).flat()) >= .9f - 1e-4f && a.p.y == 0;
        Body2 far{{10, 0, 0}, .45f, 0, 0};
        bool untouched = !pushApart(far, b) && far.p.x == 10;
        Body2 same{{.4f, 0, 0}, .45f, .7f, 0};
        pushApart(same, b);
        bool coincident = len((same.p - b.p).flat()) >= .9f - 1e-4f;
        Body2 high{{0, 5, 0}, .45f, 0, 0};
        bool airOk = !pushApart(high, b);
        // Vehicle box: point inside a car at origin facing -Z (yaw 0).
        V corr = vehiclePushout({0, 0, 0}, {0, 0, 0}, 0, 2.24f, .94f, .45f);
        bool boxOk = len(corr) > 1.3f && len(vehiclePushout({5, 0, 5}, {0, 0, 0}, 0, 2.24f, .94f, .45f)) == 0;
        // Seat offsets in driver-local space (x fwd, z drive side; at
        // yaw 0 forward is -Z world and right is +X): front passenger is
        // to the driver's right, pillion is behind and raised.
        V carSeat = seatWorld({0, 0, 0}, 0, false, 1);
        V pilSeat = seatWorld({0, 0, 0}, 0, true, 2);
        bool seats = near(carSeat.x, .62f, .01f) && near(pilSeat.z, .62f, .01f) && near(pilSeat.y, .18f, .01f);
        verify(resolved && untouched && coincident && airOk && boxOk && seats,
               "Player pushout resolves overlap, ignores range/air, and seats place passengers right");
        // Seat fields round-trip on a passenger avatar (#28).
        Message m;
        m.type = MSG_STATE;
        m.from = 2;
        m.slot = 2;
        m.clockHour = 10;
        m.name = "PAX";
        m.avatar = moving(1, 2, DRIVER);
        m.avatar.flags = AV_PASSENGER;
        m.avatar.seat = 1;
        m.avatar.vehicleType = TAXI;
        auto bytes = encode(m);
        Message d;
        bool ok = decode(bytes.data(), bytes.size(), d) && d.avatar.seat == 1 && (d.avatar.flags & AV_PASSENGER);
        verify(ok, "Passenger avatar round-trips driver slot and AV_PASSENGER flag");
    }

    // ------------------------------------------------------- session logic
    {
        FakeNet n;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        auto* cs = attach(n, keep, lanIp(20, 50001));
        Node host, client;
        float t = 0;
        host.host(hs, "ROOF", t);
        client.join(cs, hs->self, "ANA", t);
        Avatar ha = moving(100, 200, MOTO), ca = moving(-5, 3, SKATE);
        ha.vehicleType = SPORTBIKE;
        run({&host, &client}, {&ha, &ca}, t, .5f, 19.25f);
        Avatar spawn;
        bool seated = client.role() == Node::CLIENT && client.slot() == 2 && client.takeSpawn(spawn) &&
                      near(spawn.p.x, 100) && near(client.clockHour(), 19.25f, .01f);
        verify(seated, "LAN client is seated in slot 2 with the host's spawn point and clock");
        ca.spin = 2.5f;
        ca.air = .8f;
        run({&host, &client}, {&ha, &ca}, t, .5f, 19.25f);
        Avatar seenByHost, seenByClient;
        bool hostSees = host.sample(2, t, seenByHost) && near(seenByHost.p.x, -5) && seenByHost.travel == SKATE &&
                        near(seenByHost.spin, 2.5f);
        bool clientSees = client.sample(1, t, seenByClient) && near(seenByClient.p.z, 200) &&
                          seenByClient.travel == MOTO && seenByClient.vehicleType == SPORTBIKE;
        verify(hostSees && clientSees, "LAN host and client see each other's position, ride and tricks");
        verify(host.peer(2).name == "ANA" && client.peer(1).name == "ROOF" && host.players() == 2,
               "LAN roster carries both player names");
        // The client's own clock never overrides the host's.
        for (int i = 0; i < 30; i++) {
            t += 1.f / 60;
            host.update(t, ha, 7.f);
            client.update(t, ca, 15.f);
        }
        verify(near(client.clockHour(), 7.f, .01f), "LAN session clock follows the host only");
    }
    {
        // Three players, 35% packet loss: relay + reliable events.
        FakeNet n;
        n.loss = .35f;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        auto* as = attach(n, keep, lanIp(21, 50001));
        auto* bs = attach(n, keep, lanIp(22, 50002));
        Node host, a, b;
        float t = 0;
        host.host(hs, "HOST", t);
        a.join(as, hs->self, "ALEX", t);
        b.join(bs, hs->self, "BEA", t);
        Avatar ha = moving(0, 0), aa = moving(10, 0, BMX), ba = moving(-10, 0, ON_FOOT);
        run({&host, &a, &b}, {&ha, &aa, &ba}, t, 3.f);
        bool seated = a.online() && b.online() && a.slot() != b.slot() && host.players() == 3;
        Avatar seen;
        bool relay = a.sample(b.slot(), t, seen) && near(seen.p.x, -10) && b.sample(a.slot(), t, seen) &&
                     near(seen.p.x, 10) && a.peer(b.slot()).name == "BEA" && b.peer(a.slot()).name == "ALEX";
        verify(seated && relay, "LAN host relays players to each other under 35% packet loss");
        a.takeEvents();
        b.takeEvents();
        host.takeEvents();
        for (int i = 0; i < 40; i++) {
            Event e;
            e.kind = EV_TRICK;
            e.value = 100 + i;
            e.text = "360";
            a.send(e);
            if (i % 4 == 0) run({&host, &a, &b}, {&ha, &aa, &ba}, t, .05f);
        }
        run({&host, &a, &b}, {&ha, &aa, &ba}, t, 4.f);
        auto count = [&](vector<Event> evs) {
            std::map<int, int> seenValues;
            bool origin = true;
            int last = 0;
            for (auto& e : evs)
                if (e.kind == EV_TRICK) {
                    seenValues[e.value]++;
                    origin = origin && e.origin == a.slot() && e.value > last;
                    last = e.value;
                }
            bool once = seenValues.size() == 40;
            for (auto& kv : seenValues) once = once && kv.second == 1;
            return once && origin;
        };
        bool hostGot = count(host.takeEvents()), bGot = count(b.takeEvents());
        verify(hostGot && bGot, "LAN reliable events arrive exactly once, in order, at every peer despite loss");
        verify(n.dropped > 50, "LAN loss test really dropped packets");
        // Clean leave: B says bye, everyone hears.
        n.loss = 0;
        int bSlot = b.slot();
        b.leave();
        run({&host, &a}, {&ha, &aa}, t, .5f);
        bool heard = false;
        for (auto& e : a.takeEvents()) heard = heard || (e.kind == EV_LEAVE && e.text == "BEA");
        verify(heard && host.players() == 2 && !a.peer(bSlot).present && !host.peer(bSlot).present,
               "LAN leave is announced and the seat is freed");
    }
    {
        // Spoofing another seat's snapshot is ignored by the host.
        FakeNet n;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        auto* as = attach(n, keep, lanIp(21, 50001));
        auto* bs = attach(n, keep, lanIp(22, 50002));
        Node host, a, b;
        float t = 0;
        host.host(hs, "H", t);
        a.join(as, hs->self, "A", t);
        b.join(bs, hs->self, "B", t);
        Avatar ha = moving(0, 0), aa = moving(10, 0), ba = moving(-10, 0);
        run({&host, &a, &b}, {&ha, &aa, &ba}, t, 1.f);
        Message fake;
        fake.type = MSG_STATE;
        fake.from = uint8_t(a.slot());
        fake.slot = uint8_t(b.slot());
        fake.seq = 1u << 30;
        fake.avatar = moving(999, 999);
        as->send(encode(fake), hs->self);
        run({&host, &a, &b}, {&ha, &aa, &ba}, t, .1f);
        Avatar seen;
        verify(host.sample(b.slot(), t, seen) && near(seen.p.x, -10), "LAN host ignores snapshots spoofing another seat");
    }
    {
        // Timeouts both ways, and the host leaving.
        FakeNet n;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        auto* cs = attach(n, keep, lanIp(20, 50001));
        Node host, client;
        float t = 0;
        host.host(hs, "H", t);
        client.join(cs, hs->self, "C", t);
        Avatar ha, ca;
        run({&host, &client}, {&ha, &ca}, t, .5f);
        // Client goes silent (crashed): host drops it after kPeerTimeout.
        for (int i = 0; i < int((kPeerTimeout + .5f) * 60); i++) {
            t += 1.f / 60;
            host.update(t, ha, 8);
        }
        bool dropped = host.players() == 1;
        bool leftEvent = false;
        for (auto& e : host.takeEvents()) leftEvent = leftEvent || e.kind == EV_LEAVE;
        verify(dropped && leftEvent, "LAN host drops a silent client after the timeout");
        // Host vanishes: the client returns to single-player on its own.
        Node c2;
        auto* c2s = attach(n, keep, lanIp(30, 50003));
        c2.join(c2s, hs->self, "D", t);
        run({&host, &c2}, {&ha, &ca}, t, .5f);
        bool joined = c2.online();
        for (int i = 0; i < int((kHostTimeout + .5f) * 60); i++) {
            t += 1.f / 60;
            c2.update(t, ca, 8);
        }
        string why;
        verify(joined && !c2.active() && c2.takeEnded(why) && why.find("HOST LOST") != string::npos,
               "LAN client falls back to single-player when the host goes silent");
        Node c3;
        auto* c3s = attach(n, keep, lanIp(31, 50004));
        c3.join(c3s, hs->self, "E", t);
        run({&host, &c3}, {&ha, &ca}, t, .5f);
        host.leave();
        run({&c3}, {&ca}, t, .2f);
        verify(c3.takeEnded(why) && why.find("HOST LEFT") != string::npos, "LAN host quitting ends the session cleanly");
        // Nobody there at all.
        Node c4;
        auto* c4s = attach(n, keep, lanIp(32, 50005));
        c4.join(c4s, lanIp(99, kPort), "F", t);
        run({&c4}, {&ca}, t, 7.f);
        verify(c4.takeEnded(why) && why.find("NO HOST") != string::npos, "LAN join to an empty address gives up");
    }
    {
        // Seats run out at eight; other protocol versions are turned away.
        FakeNet n;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        Node host;
        float t = 0;
        host.host(hs, "H", t);
        vector<std::unique_ptr<Node>> clients;
        vector<Node*> all{&host};
        Avatar idle;
        vector<Avatar*> who{&idle};
        for (int i = 0; i < kMaxPlayers; i++) {
            clients.push_back(std::make_unique<Node>());
            clients.back()->join(attach(n, keep, lanIp(40 + i, uint16_t(51000 + i))), hs->self, "P", t);
            all.push_back(clients.back().get());
            who.push_back(&idle);
        }
        run(all, who, t, 1.f);
        int seated = 0;
        string why, lastWhy;
        for (auto& c : clients) {
            seated += c->online();
            if (c->takeEnded(why)) lastWhy = why;
        }
        verify(seated == kMaxPlayers - 1 && host.players() == kMaxPlayers && lastWhy == "GAME IS FULL",
               "LAN host seats seven guests and turns the eighth away");
        auto* old = attach(n, keep, lanIp(60, 52000));
        Message hello;
        hello.type = MSG_HELLO;
        hello.version = 1;
        hello.nonce = 77;
        old->send(encode(hello), hs->self);
        run({&host}, {&idle}, t, .1f);
        Message reply;
        bool rejected = false;
        while (!old->inbox.empty()) {
            auto& pkt = old->inbox.front().first;
            if (decode(pkt.data(), pkt.size(), reply) && reply.type == MSG_REJECT && reply.nonce == 77)
                rejected = rejected || reply.reason == REJECT_VERSION || reply.reason == REJECT_FULL;
            old->inbox.pop_front();
        }
        verify(rejected, "LAN host answers a mismatched build with a reject");
    }
    {
        // Discovery: a host on the LAN is listed once, then forgotten.
        FakeNet n;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        auto* ps = attach(n, keep, lanIp(10, 53000));  // same machine as the host
        auto* qs = attach(n, keep, lanIp(11, 53001));  // another machine
        Node host;
        Browser near, far;
        float t = 0;
        host.host(hs, "ATTIC", t);
        near.start(ps);
        far.start(qs);
        Avatar idle;
        for (int i = 0; i < 90; i++) {
            t += 1.f / 60;
            host.update(t, idle, 8);
            near.update(t);
            far.update(t);
        }
        bool found = far.hosts().size() == 1 && far.hosts()[0].name == "ATTIC" && far.hosts()[0].at == hs->self &&
                     far.hosts()[0].players == 1;
        bool once = near.hosts().size() == 1 && near.hosts()[0].at.ip != kLoopback;
        host.leave();
        for (int i = 0; i < 300; i++) {
            t += 1.f / 60;
            far.update(t);
        }
        verify(found && once && far.hosts().empty(), "LAN discovery lists a host once and forgets it when it leaves");
    }

    {
        // Shared world (protocol v4): Npc codec round-trip + bounds.
        Message m;
        m.type = MSG_NPC;
        m.from = 1;
        m.seq = 41;
        m.chunk = 1;
        m.chunks = 3;
        Npc car;
        car.id = 7;
        car.kind = PATROL;
        car.paint = 0;
        car.flags = NPC_SIREN | NPC_OCCUPIED;
        car.p = {-100.f, 1.f, 55.5f};
        car.yaw = 1.25f;
        car.speed = -12.5f;
        car.wheel = 44.25f;
        car.action = .7f;
        Npc ped;
        ped.id = 152;
        ped.kind = NPC_OFFICER;
        ped.p = {3.f, .1f, -4.f};
        ped.yaw = -2.f;
        ped.speed = 9.75f;
        ped.wheel = .8f;
        m.npcs = {car, ped};
        auto bytes = encode(m);
        Message d;
        bool ok = decode(bytes.data(), bytes.size(), d) && d.type == MSG_NPC && d.seq == 41 && d.chunk == 1 &&
                  d.chunks == 3 && d.npcs.size() == 2 && d.npcs[0].id == 7 && d.npcs[0].kind == PATROL &&
                  d.npcs[0].flags == (NPC_SIREN | NPC_OCCUPIED) && d.npcs[0].p.z == car.p.z &&
                  d.npcs[0].speed == car.speed && d.npcs[0].action == car.action && d.npcs[1].id == 152 &&
                  d.npcs[1].kind == NPC_OFFICER && d.npcs[1].wheel == ped.wheel;
        verify(ok && bytes.size() < 120, "LAN NPC chunk round-trips cars and officers within one small datagram");
        Message bad = m;
        bad.npcs[0].kind = 99;
        auto badKind = encode(bad);
        bad = m;
        bad.npcs[0].flags = 64;
        auto badFlag = encode(bad);
        bad = m;
        bad.chunk = 3;
        auto badChunk = encode(bad);
        bad = m;
        bad.npcs[1].kind = -9;
        auto badPed = encode(bad);
        verify(!decode(badKind.data(), badKind.size(), d) && !decode(badFlag.data(), badFlag.size(), d) &&
                   !decode(badChunk.data(), badChunk.size(), d) && !decode(badPed.data(), badPed.size(), d),
               "LAN NPC decoder rejects bad bodies, flags, chunk indices and ped kinds");
    }
    {
        // Two-generation NPC blending: smooth motion, teleport snap,
        // recycled-kind snap, and vanished entities drop out.
        NpcPair pair;
        Npc a;
        a.id = 5;
        a.kind = TAXI;
        a.p = {0, 0, 0};
        a.yaw = .2f;
        a.speed = 10;
        std::map<uint16_t, Npc> g1{{uint16_t(5), a}, {uint16_t(9), a}};
        pair.push(1, std::map<uint16_t, Npc>(g1), 10.f);
        Npc b = a;
        b.p = {2, 0, 0};
        b.yaw = .4f;
        std::map<uint16_t, Npc> g2{{uint16_t(5), b}};  // entity 9 vanished
        pair.push(2, std::map<uint16_t, Npc>(g2), 10.1f);
        Npc out;
        bool blended = pair.sample(10.15f, out, 5) && near(out.p.x, 1.f, .02f);
        bool gone = !pair.sample(10.15f, out, 9);
        Npc farEnt = b;
        farEnt.p = {500, 0, 0};
        pair.push(3, {{uint16_t(5), farEnt}}, 10.2f);
        bool snapped = pair.sample(10.25f, out, 5) && out.p.x == 500;
        verify(blended && gone && snapped, "NPC blending interpolates, snaps teleports and drops vanished entities");
    }
    {
        // Host -> client: a late joiner receives the current world;
        // chunks reassemble; a client never originates NPCs.
        FakeNet n;
        std::vector<std::unique_ptr<FakeSocket>> keep;
        auto* hs = attach(n, keep, lanIp(10, kPort));
        auto* cs = attach(n, keep, lanIp(20, 50001));
        Node host, client;
        float t = 0;
        host.host(hs, "ROOF", t);
        client.join(cs, hs->self, "ANA", t);
        Avatar ha = moving(0, 0);
        Avatar ca = moving(2, 0);
        vector<Npc> world;
        for (int i = 0; i < 90; i++) {
            Npc npc;
            npc.id = uint16_t(i);
            npc.kind = i % 14;
            npc.p = {float(i), 0, 0};
            npc.speed = 5;
            world.push_back(npc);
        }
        host.setNpcs(world);
        run({&host, &client}, {&ha, &ca}, t, 1.f);
        bool lateJoin = client.npcGeneration() > 0 && client.npcs().size() >= 80 && client.npcs().count(0) &&
                        client.npcs().count(89);
        Npc sampledCar;
        bool sampled = client.sampleNpc(3, t, sampledCar) && sampledCar.kind == 3 && sampledCar.p.x == 3;
        verify(lateJoin && sampled, "Late joiner receives the host's current NPC world, chunked and complete");
        // A forged MSG_NPC from the client is ignored by the host.
        client.setNpcs(world);
        Message fake;
        fake.type = MSG_NPC;
        fake.from = 2;
        fake.seq = 999;
        fake.npcs = world;
        cs->send(encode(fake), hs->self);
        run({&host, &client}, {&ha, &ca}, t, .3f);
        verify(host.npcGeneration() == 0, "Clients cannot inject NPC state into the host");
    }
    {
        // Game integration: a hosting game's street reaches a bare guest
        // node; a joining game suppresses its local street and renders
        // the host's entities instead (protocol v4).
        float simT = 0;
        lan.clock = [&] { return simT; };
        string err;
        // Probe for a free port exactly like the real-UDP block does, then
        // release it: the Game binds it when asked to host.
        uint16_t sport = 47860;
        for (uint16_t p = 47860; p < 47920; p++) {
            auto probe = openUdp(p, err);
            if (probe) {
                sport = p;
                break;
            }
        }
        lan.hostPort = sport;
        Game hostGame;
        hostGame.reset(true);
        bool hosted = lan.host("WORLDHOST", err);
        auto guestSock = openUdp(0, err);
        Node guest;
        guest.join(guestSock.get(), {kLoopback, sport}, "GUEST", simT);
        Input k;
        Avatar ga;
        auto pump2 = [&](int ticks) {
            for (int i = 0; i < ticks; i++) {
                simT += 1.f / 60;
                hostGame.update(k);
                k.consume();
                guest.update(simT, ga, 0);
                std::this_thread::sleep_for(std::chrono::microseconds(300));
            }
        };
        for (int i = 0; i < 24 && !(guest.online() && guest.npcGeneration() > 0); i++) pump2(30);
        bool worldArrived = guest.online() && guest.npcGeneration() > 0 && !guest.npcs().empty();
        verify(hosted && worldArrived, "Guest of a hosting game receives its street as NPC generations");
        // Now the guest side as a real Game: it must not stream/simulate
        // its own city while seated, and the host's cars must appear in
        // its pool (not hidden) after applyReplicated.
        lan.leave();
        guest.leave();
        pump2(5);
        float simT2 = 0;
        lan.clock = [&] { return simT2; };
        Node bareHost;
        std::unique_ptr<Socket> hs2;
        for (uint16_t p = sport; p < sport + 30 && !hs2; p++)
            if ((hs2 = openUdp(p, err))) sport = p;
        bareHost.host(hs2.get(), "BARE", simT2);
        Game clientGame;
        Input k2;
        Avatar ha2 = moving(0, 0);
        bool joined = lan.join("127.0.0.1:" + std::to_string(sport), "JOINY", err);
        clientGame.mode = MULTIPLAYER;
        vector<Npc> world2;
        for (int i = 0; i < 6; i++) {
            Npc npc;
            npc.id = uint16_t(i);
            npc.kind = i == 0 ? PATROL : TAXI;
            npc.p = {float(i * 3), 0, 30};
            npc.speed = 8;
            npc.flags = net::NPC_OCCUPIED;
            world2.push_back(npc);
        }
        bareHost.setNpcs(world2);
        for (int i = 0; i < 240 && clientGame.mode != RIDE; i++) {
            simT2 += 1.f / 120;
            bareHost.update(simT2, ha2, 10.f);
            clientGame.update(k2);
            k2.consume();
        }
        for (int i = 0; i < 60; i++) {
            simT2 += 1.f / 120;
            bareHost.update(simT2, ha2, 10.f);
            clientGame.update(k2);
            k2.consume();
        }
        int visibleCars = 0;
        for (auto& c : clientGame.street.cars)
            visibleCars += !c.hidden;
        bool applied = joined && clientGame.mode == RIDE && clientGame.replicatedWorld() && visibleCars >= 5;
        verify(applied, "Joined game applies the host world and suppresses its own street simulation");
        lan.clock = nullptr;
        lan.hostPort = uint16_t(kPort);
    }

    // ------------------------------------------------------ real UDP sockets
    std::unique_ptr<Socket> hostSock;
    uint16_t port = 0;
    {
        string err;
        for (uint16_t p = 47690; p < 47720 && !hostSock; p++)
            if ((hostSock = openUdp(p, err))) port = p;
        auto clientSock = openUdp(0, err);
        auto probeSock = openUdp(0, err);
        bool opened = hostSock && clientSock && probeSock && clientSock->localPort() != 0;
        Node host, client;
        Browser browser;
        bool seated = false, sees = false, found = false;
        if (opened) {
            float t = 0;
            host.host(hostSock.get(), "LOOP", t);
            client.join(clientSock.get(), {kLoopback, port}, "BACK", t);
            browser.start(probeSock.get(), port);
            Avatar ha = moving(3, 4, BMX), ca = moving(7, 8, SKATE);
            for (int i = 0; i < 400 && !(seated && sees && found); i++) {
                t += 1.f / 60;
                host.update(t, ha, 12);
                client.update(t, ca, 3);
                browser.update(t);
                Avatar s;
                seated = client.online();
                sees = host.sample(2, t, s) && near(s.p.x, 7) && client.sample(1, t, s) && near(s.p.x, 3);
                for (auto& h : browser.hosts()) found = found || h.name == "LOOP";
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        verify(opened && seated && sees, "LAN session works over real UDP loopback sockets");
        verify(found, "LAN discovery finds a host over real UDP");
        client.leave();
        host.leave();
        string busy;
        auto clash = port ? openUdp(port, busy) : nullptr;
        verify(!clash && !busy.empty(), "LAN host port is exclusive: a second host can't steal it");
    }

    // ------------------------------------------------------- game integration
    {
        // This game hosts; a bare Node plays the guest over loopback UDP.
        float simT = 0;
        lan.clock = [&] { return simT; };
        lan.hostPort = port;
        hostSock.reset();
        Game g;
        g.reset(true);
        Input k;
        string err;
        bool hosted = lan.host("HOSTY", err);
        auto guestSock = openUdp(0, err);
        Node guest;
        guest.join(guestSock.get(), {kLoopback, port}, "GUEST", simT);
        Avatar ga = moving(g.pose.p.x + 4, g.pose.p.z, SKATE);
        ga.spin = 1.2f;
        auto pump = [&](int ticks) {
            for (int i = 0; i < ticks; i++) {
                simT += 1.f / 60;
                g.update(k);
                k.consume();
                guest.update(simT, ga, 0);
                std::this_thread::sleep_for(std::chrono::microseconds(300));
            }
        };
        pump(60);
        Avatar spawn;
        bool spawnAtHost = guest.takeSpawn(spawn) && len(spawn.p - g.pose.p) < 6.f &&
                           near(guest.clockHour(), g.dayNight.clockHours, .05f);
        verify(hosted && guest.online() && spawnAtHost, "Hosting game seats a guest at its position and time of day");
        ga.p = g.pose.p + V(4, 0, 0);
        pump(20);
        const Extra* ghost = nullptr;
        for (auto& e : g.pose.scene)
            if (e.ghost) ghost = &e;
        verify(ghost && len(ghost->p - ga.p) < .5f && ghost->ghost->travel == SKATE && near(ghost->ghost->spin, 1.2f, .05f),
               "Remote player is added to the scene with their ride and trick pose");
        // Issue #34: the guest climbs into the host's car. A passenger
        // broadcasts the DRIVER travel kind with AV_PASSENGER; on the
        // driver's screen that must yield a seated ghost (seatDriver set)
        // and NO second vehicle extra — the host drives the one car.
        {
            ga.travel = DRIVER;
            ga.flags = AV_PASSENGER;
            ga.seat = 1;  // host slot
            ga.vehicleType = TAXI;
            ga.p = g.pose.p + V(4, 0, 0);  // advisory; host is the authority
            pump(30);
            const Extra* pax = nullptr;
            int paxVehicles = 0;
            for (auto& e : g.pose.scene) {
                if (e.id == 70002) pax = &e;  // 70000 + guest slot 2
                if (!e.ghost && e.id >= 70000 && e.kind >= 0) paxVehicles++;
            }
            bool seatedGhost = pax && pax->ghost && pax->ghost->seatDriver == 1 && pax->ghost->seatKind == 1 &&
                               pax->ghost->travel == ON_FOOT && pax->ghost->speed == 0;
            verify(seatedGhost && paxVehicles == 0,
                   "Passenger in driver's car draws seated with no second car (#34)");
            // A pillion likewise: MOTO ghost flagged seatKind 2, no vehicle.
            ga.travel = MOTO;
            ga.vehicleType = CRUISER;
            pump(30);
            pax = nullptr;
            paxVehicles = 0;
            for (auto& e : g.pose.scene) {
                if (e.id == 70002) pax = &e;
                if (!e.ghost && e.id >= 70000 && e.kind >= 0) paxVehicles++;
            }
            bool pillion = pax && pax->ghost && pax->ghost->seatDriver == 1 && pax->ghost->seatKind == 2 &&
                           pax->ghost->travel == MOTO;
            verify(pillion && paxVehicles == 0, "Passenger on driver's motorcycle draws as pillion with no second bike (#34)");
            ga.travel = SKATE;
            ga.flags = 0;
            ga.seat = 0;
            ga.vehicleType = 0;
            pump(30);
        }
        Avatar hostSeen;
        verify(guest.sample(1, simT, hostSeen) && len(hostSeen.p - g.pose.p) < .5f && hostSeen.travel == g.pose.travel,
               "Guest sees the hosting player's live position and ride");
        Event trick;
        trick.kind = EV_TRICK;
        trick.value = 720;
        trick.text = "BACKFLIP";
        guest.send(trick);
        pump(15);
        bool fed = false;
        for (auto& line : g.lanFeed) fed = fed || line.text.find("BACKFLIP") != string::npos;
        verify(fed, "Guest's landed trick shows in the host's session feed");
        // The guest shoots the host: friendly fire knocks them down.
        g.mercy = 0;
        Event hit;
        hit.kind = EV_HIT;
        hit.value = 1;
        hit.at = g.pose.p;
        guest.send(hit);
        pump(15);
        verify(g.pose.skeleton != nullptr, "Getting shot by another player knocks you down");
        pump(4 * 60);
        // The host's own events reach the guest.
        guest.takeEvents();
        g.reset(true);
        g.changeTravel(SKATE);
        pump(20);
        bool mount = false;
        for (auto& e : guest.takeEvents()) mount = mount || (e.kind == EV_MOUNT && e.value == SKATE);
        verify(mount, "Host changing ride is announced to the guest");
        guest.leave();
        pump(10);
        bool left = false;
        for (auto& line : g.lanFeed) left = left || line.text.find("GUEST") != string::npos;
        lan.leave();
        pump(5);
        bool none = true;
        for (auto& e : g.pose.scene) none = none && !e.ghost;
        verify(left && none && !lan.node.active(), "Leaving the session removes remote players (single-player again)");
    }
    {
        // This game joins; a bare Node hosts at a chosen time of day.
        float simT = 0;
        lan.clock = [&] { return simT; };
        string err;
        std::unique_ptr<Socket> hs;
        for (uint16_t p = 47730; p < 47760 && !hs; p++)
            if ((hs = openUdp(p, err))) port = p;
        Node host;
        host.host(hs.get(), "BIGHOST", simT);
        Game g;
        Input k;
        Avatar ha = moving(-342, 7, BMX);  // Jersey dock park
        ha.p.y = ground(ha.p);
        bool joined = lan.join("127.0.0.1:" + std::to_string(port), "JOINY", err);
        g.mode = MULTIPLAYER;  // joined from the LAN menu
        for (int i = 0; i < 120 && g.mode != RIDE; i++) {
            simT += 1.f / 60;
            host.update(simT, ha, 22.5f);
            g.update(k);
            k.consume();
            std::this_thread::sleep_for(std::chrono::microseconds(300));
        }
        for (int i = 0; i < 30; i++) {
            simT += 1.f / 60;
            host.update(simT, ha, 22.5f);
            g.update(k);
            k.consume();
        }
        verify(joined && g.mode == RIDE && len((g.pose.p - ha.p).flat()) < 7.f,
               "Joining game spawns beside the host in the host's world");
        verify(near(g.dayNight.clockHours, 22.5f, .05f) && g.dayNight.night > .5f,
               "Joining game adopts the host's time of day");
        Avatar seen;
        verify(host.sample(lan.node.slot(), simT, seen) && len(seen.p - g.pose.p) < .5f,
               "Host sees the joined game's player");
        host.leave();
        for (int i = 0; i < 10; i++) {
            simT += 1.f / 60;
            g.update(k);
            k.consume();
        }
        verify(!lan.node.active() && g.notice.find("HOST LEFT") != string::npos,
               "Joined game returns to single-player when the host quits");
        lan.clock = nullptr;
        lan.hostPort = uint16_t(kPort);
    }
}

// Headless LAN diagnostic: `--lan-peer host [seconds]` or
// `--lan-peer join <address|find> [seconds]`. Plays a scripted rider in
// circles, prints what it hears, and exits 0 once it has seen another
// player move and received one of their events. Lets two machines prove
// they can play together without starting the game.
int lanPeer(int argc, char** argv) {
    string role = argc > 2 ? argv[2] : "";
    bool hosting = role == "host";
    string target = !hosting && argc > 3 ? argv[3] : "find";
    float seconds = float(atof(argc > (hosting ? 3 : 4) ? argv[hosting ? 3 : 4] : "30"));
    if (seconds <= 0) seconds = 30;
    if (!hosting && role != "join") {
        printf("usage: --lan-peer host [seconds] | --lan-peer join <address|find> [seconds]\n");
        return 2;
    }
    auto clock = [start = std::chrono::steady_clock::now()] {
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
    };
    string err;
    auto sock = openUdp(hosting ? uint16_t(kPort) : 0, err);
    if (!sock) {
        printf("socket: %s\n", err.c_str());
        return 1;
    }
    Node node;
    Address at;
    if (hosting) {
        node.host(sock.get(), "PEER HOST", clock());
        printf("hosting on UDP %d\n", kPort);
    } else {
        if (target == "find") {
            auto probe = openUdp(0, err);
            Browser b;
            b.start(probe.get());
            float until = clock() + 6;
            while (clock() < until && b.hosts().empty()) {
                b.update(clock());
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            if (b.hosts().empty()) {
                printf("no hosts found on the LAN\n");
                return 1;
            }
            at = b.hosts()[0].at;
            printf("found host \"%s\" at %s (%d player)\n", b.hosts()[0].name.c_str(), toString(at).c_str(),
                   b.hosts()[0].players);
        } else if (!parseAddress(target, uint16_t(kPort), at)) {
            printf("bad address %s\n", target.c_str());
            return 2;
        }
        node.join(sock.get(), at, "PEER GUEST", clock());
        printf("joining %s\n", toString(at).c_str());
    }
    bool sawMove = false, gotEvent = false, sentEvent = false;
    V firstSeen;
    bool haveFirst = false;
    float lastPrint = 0, joinedAt = -1;
    while (clock() < seconds && !(sawMove && gotEvent && clock() - joinedAt > 2)) {
        float t = clock();
        Avatar me;
        me.p = {20 * cosf(t * .5f), 0, 20 * sinf(t * .5f)};
        me.yaw = t * .5f + 1.57f;
        me.speed = 10;
        me.spin = fmodf(t * 3, 6.28f);
        node.update(t, me, fmodf(9 + t / 60, 24));
        Avatar spawn;
        if (node.takeSpawn(spawn)) {
            printf("seated in slot %d; host at (%.1f, %.1f), clock %.2f h\n", node.slot(), spawn.p.x, spawn.p.z,
                   node.clockHour());
        }
        if (node.online() && joinedAt < 0) joinedAt = t;
        for (auto& e : node.takeEvents()) {
            printf("event from slot %d: kind %d value %d %s\n", e.origin, e.kind, e.value, e.text.c_str());
            if (e.kind == EV_TRICK) gotEvent = true;
        }
        string why;
        if (node.takeEnded(why)) {
            printf("session ended: %s\n", why.c_str());
            return 1;
        }
        for (int s = 1; s <= kMaxPlayers; s++) {
            Avatar a;
            if (!node.sample(s, t, a)) continue;
            if (!haveFirst) {
                firstSeen = a.p;
                haveFirst = true;
            } else if (len(a.p - firstSeen) > 3) {
                sawMove = true;
            }
        }
        if (node.online() && !sentEvent && node.players() > 1 && t - joinedAt > 1) {
            Event e;
            e.kind = EV_TRICK;
            e.value = 360;
            e.text = "HELLO FROM " + string(hosting ? "HOST" : "GUEST");
            node.send(e);
            sentEvent = true;
        }
        if (t - lastPrint > 2) {
            lastPrint = t;
            auto names = node.roster();
            string joined;
            for (auto& n : names) joined += (joined.empty() ? "" : ", ") + n;
            printf("[%4.1fs] %s | players: %s\n", t, node.status().c_str(), joined.c_str());
        }
        fflush(stdout);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    // Linger so the other side gets our final acks, then leave cleanly.
    float linger = clock() + 2;
    while (clock() < linger) {
        node.update(clock(), Avatar{}, 9);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    node.leave();
    printf("%s: saw another player move: %s, got their event: %s\n", sawMove && gotEvent ? "OK" : "FAILED",
           sawMove ? "yes" : "no", gotEvent ? "yes" : "no");
    return sawMove && gotEvent ? 0 : 1;
}
