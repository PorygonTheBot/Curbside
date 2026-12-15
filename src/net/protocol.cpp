// LAN multiplayer wire codec (issue #6). See protocol.h for the layout.

#include "net/protocol.h"

#include <cmath>
#include <cstring>

namespace net {
namespace {

constexpr uint8_t kMagic0 = 'C', kMagic1 = 'B';
constexpr float kWorld = 200000.f;   // generous bound on any coordinate
constexpr uint16_t kNpcMaxId = 16000;  // street pool indices + ped offset; generous

struct Writer {
    vector<uint8_t> out;
    void u8(uint8_t v) { out.push_back(v); }
    void u16(uint16_t v) {
        u8(uint8_t(v & 0xff));
        u8(uint8_t(v >> 8));
    }
    void u32(uint32_t v) {
        for (int i = 0; i < 4; i++) u8(uint8_t((v >> (8 * i)) & 0xff));
    }
    void f32(float f) {
        uint32_t u;
        memcpy(&u, &f, 4);
        u32(u);
    }
    void v3(V v) {
        f32(v.x);
        f32(v.y);
        f32(v.z);
    }
    void str(const string& s, size_t maxLen) {
        size_t n = std::min(s.size(), maxLen);
        u8(uint8_t(n));
        for (size_t i = 0; i < n; i++) u8(uint8_t(s[i]));
    }
};

struct Reader {
    const uint8_t* d;
    size_t n, i = 0;
    bool ok = true;
    uint8_t u8() {
        if (i + 1 > n) return ok = false, 0;
        return d[i++];
    }
    uint16_t u16() {
        uint16_t lo = u8(), hi = u8();
        return uint16_t(lo | (hi << 8));
    }
    uint32_t u32() {
        uint32_t v = 0;
        for (int k = 0; k < 4; k++) v |= uint32_t(u8()) << (8 * k);
        return v;
    }
    float f32() {
        uint32_t u = u32();
        float f;
        memcpy(&f, &u, 4);
        if (!std::isfinite(f)) ok = false;
        return f;
    }
    V v3() {
        float x = f32(), y = f32(), z = f32();
        return {x, y, z};
    }
    string str(size_t maxLen) {
        uint8_t len = u8();
        if (len > maxLen || i + len > n) {
            ok = false;
            return {};
        }
        string s(reinterpret_cast<const char*>(d + i), len);
        i += len;
        return s;
    }
};

bool inWorld(V p) {
    return abs(p.x) <= kWorld && abs(p.z) <= kWorld && p.y >= -2000.f && p.y <= 2000.f;
}

bool clockOk(float h) { return h >= 0.f && h < 24.f; }

void putAvatar(Writer& w, const Avatar& a) {
    w.v3(a.p);
    for (float f : {a.yaw, a.speed, a.pitch, a.lean, a.spin, a.flip, a.bar, a.steer, a.tuck, a.air, a.grind,
                    a.pedal, a.wheel})
        w.f32(f);
    w.u8(a.travel);
    w.u8(a.vehicleType);
    w.u8(a.bike);
    w.u8(a.flags);
    w.u8(a.paint);
    w.u8(a.seat);
    if (a.flags & AV_RAGDOLL)
        for (V b : a.bones) {
            // Centimetre offsets from the avatar root: 96 bytes for a full body.
            V d = b - a.p;
            for (float c : {d.x, d.y, d.z}) w.u16(uint16_t(int16_t(limit(roundf(c * 100.f), -32000.f, 32000.f))));
        }
}

bool getAvatar(Reader& r, Avatar& a) {
    a.p = r.v3();
    float* fields[] = {&a.yaw, &a.speed, &a.pitch, &a.lean, &a.spin, &a.flip, &a.bar,
                       &a.steer, &a.tuck, &a.air, &a.grind, &a.pedal, &a.wheel};
    for (float* f : fields) *f = r.f32();
    a.travel = r.u8();
    a.vehicleType = r.u8();
    a.bike = r.u8();
    a.flags = r.u8();
    a.paint = r.u8();
    a.seat = r.u8();
    if (a.flags & AV_RAGDOLL)
        for (V& b : a.bones) {
            float x = int16_t(r.u16()) * .01f, y = int16_t(r.u16()) * .01f, z = int16_t(r.u16()) * .01f;
            b = a.p + V(x, y, z);
        }
    else
        a.bones = {};
    if (!r.ok || !inWorld(a.p)) return false;
    if (a.travel > kMaxTravel || a.vehicleType > kMaxVehicle || a.bike > 2 || a.paint > kMaxPaint) return false;
    // Seat is a slot (1..8) and only meaningful with AV_PASSENGER set.
    if (a.seat > kMaxPlayers || ((a.flags & AV_PASSENGER) == 0) != (a.seat == 0)) return false;
    if ((a.flags & AV_PASSENGER) && (a.travel != 3 && a.travel != 4)) return false;  // DRIVER/MOTO only
    // Angles and rates are bounded by the simulation; reject garbage early.
    for (float* f : fields)
        if (abs(*f) > 1e5f) return false;
    return true;
}

bool okNpc(const Npc& n) {
    if (!inWorld(n.p) || n.id > kNpcMaxId) return false;
    if (n.kind >= 0) {  // a car body
        if (n.kind > int8_t(kMaxVehicle) || n.paint > kMaxPaint) return false;
        if (abs(n.speed) > 500.f || abs(n.wheel) > 1e6f) return false;
    } else {  // a pedestrian, officer or thug
        if (n.kind < NPC_THUG) return false;
        if (abs(n.speed) > 2 * PI * 64.f) return false;  // phase stays bounded
        if (n.wheel < 0.f || n.wheel > 1.5f) return false;  // run amount
    }
    if (!std::isfinite(n.yaw) || abs(n.yaw) > 1e5f) return false;
    if (n.action < 0.f || n.action > 1.f) return false;  // door fraction
    if (n.flags & ~uint8_t(NPC_BRAKING | NPC_SIREN | NPC_SWAT | NPC_OCCUPIED | NPC_HIDDEN | NPC_FALLEN))
        return false;
    return true;
}

}  // namespace

string cleanName(string name, size_t maxLen) {
    if (name.size() > maxLen) name.resize(maxLen);
    for (char& c : name) {
        auto u = uint8_t(c);
        if (u < 32 || u >= 127) c = ' ';
    }
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    return name;
}

vector<uint8_t> encode(const Message& m) {
    Writer w;
    w.out.reserve(96);
    w.u8(kMagic0);
    w.u8(kMagic1);
    w.u8(m.type == MSG_HELLO || m.type == MSG_DISCOVER ? m.version : kProtocol);
    w.u8(m.type);
    w.u8(m.from);
    switch (m.type) {
    case MSG_STATE:
        w.u32(m.seq);
        w.u8(m.slot);
        w.f32(m.clockHour);
        w.str(cleanName(m.name), kNameMax);
        putAvatar(w, m.avatar);
        break;
    case MSG_HELLO:
        // Layout frozen across protocol versions so old/new builds can
        // always tell each other why they can't play together.
        w.u32(m.nonce);
        w.str(cleanName(m.name), kNameMax);
        break;
    case MSG_WELCOME:
        w.u32(m.nonce);
        w.u8(m.slot);
        w.f32(m.clockHour);
        w.str(cleanName(m.name), kNameMax);
        putAvatar(w, m.avatar);
        break;
    case MSG_REJECT:
        w.u32(m.nonce);
        w.u8(m.reason);
        break;
    case MSG_EVENT:
        w.u32(m.seq);
        w.u8(m.event.kind);
        w.u8(m.event.origin);
        w.u32(uint32_t(m.event.value));
        w.u32(uint32_t(m.event.extra));
        w.v3(m.event.at);
        w.str(cleanName(m.event.text, kTextMax), kTextMax);
        break;
    case MSG_ACK:
        w.u32(m.seq);
        break;
    case MSG_BYE:
        break;
    case MSG_DISCOVER:
        w.u32(m.nonce);
        break;
    case MSG_NPC: {
        w.u32(m.seq);
        w.u8(m.chunk);
        w.u8(m.chunks);
        size_t count = std::min(m.npcs.size(), size_t(Message::kNpcChunk));
        w.u8(uint8_t(count));
        for (size_t i = 0; i < count; i++) {
            const Npc& n = m.npcs[i];
            w.u16(n.id);
            w.u8(uint8_t(n.kind));
            w.u8(n.paint);
            w.u8(n.flags);
            w.v3(n.p);
            w.f32(n.yaw);
            w.f32(n.speed);
            w.f32(n.wheel);
            w.f32(n.action);
        }
        break;
    }
    case MSG_BEACON:
        w.u32(m.nonce);
        w.u32(m.seq);  // host session id: dedupes a host heard on two interfaces
        w.u8(m.players);
        w.f32(m.clockHour);
        w.str(cleanName(m.name), kNameMax);
        break;
    default:
        break;
    }
    return w.out;
}

bool decode(const uint8_t* data, size_t len, Message& out) {
    if (!data || len < 5 || len > 1024 || data[0] != kMagic0 || data[1] != kMagic1) return false;
    Reader r{data, len, 2};
    Message m;
    m.version = r.u8();
    m.type = r.u8();
    m.from = r.u8();
    if (m.from > kMaxPlayers) return false;
    // Only the version-frozen messages are readable from other versions.
    if (m.version != kProtocol && m.type != MSG_HELLO && m.type != MSG_DISCOVER) return false;
    switch (m.type) {
    case MSG_STATE:
        m.seq = r.u32();
        m.slot = r.u8();
        m.clockHour = r.f32();
        m.name = r.str(kNameMax);
        if (!getAvatar(r, m.avatar) || m.slot < 1 || m.slot > kMaxPlayers || !clockOk(m.clockHour)) return false;
        break;
    case MSG_HELLO:
        m.nonce = r.u32();
        m.name = r.str(kNameMax);
        break;
    case MSG_WELCOME:
        m.nonce = r.u32();
        m.slot = r.u8();
        m.clockHour = r.f32();
        m.name = r.str(kNameMax);
        if (!getAvatar(r, m.avatar) || m.slot < 2 || m.slot > kMaxPlayers || !clockOk(m.clockHour)) return false;
        break;
    case MSG_REJECT:
        m.nonce = r.u32();
        m.reason = r.u8();
        if (m.reason != REJECT_FULL && m.reason != REJECT_VERSION) return false;
        break;
    case MSG_EVENT:
        m.seq = r.u32();
        m.event.kind = r.u8();
        m.event.origin = r.u8();
        m.event.value = int32_t(r.u32());
        m.event.extra = int32_t(r.u32());
        m.event.at = r.v3();
        m.event.text = r.str(kTextMax);
        if (m.event.kind < EV_JOIN || m.event.kind > EV_LAST || m.event.origin < 1 ||
            m.event.origin > kMaxPlayers || !inWorld(m.event.at))
            return false;
        break;
    case MSG_ACK:
        m.seq = r.u32();
        break;
    case MSG_BYE:
        break;
    case MSG_DISCOVER:
        m.nonce = r.u32();
        break;
    case MSG_NPC: {
        m.seq = r.u32();
        m.chunk = r.u8();
        m.chunks = r.u8();
        uint8_t count = r.u8();
        if (m.chunks < 1 || m.chunks > 64 || m.chunk >= m.chunks || count > Message::kNpcChunk) return false;
        for (int i = 0; i < count; i++) {
            Npc n;
            n.id = r.u16();
            n.kind = int8_t(r.u8());
            n.paint = r.u8();
            n.flags = r.u8();
            n.p = r.v3();
            n.yaw = r.f32();
            n.speed = r.f32();
            n.wheel = r.f32();
            n.action = r.f32();
            if (!okNpc(n)) return false;
            m.npcs.push_back(n);
        }
        break;
    }
    case MSG_BEACON:
        m.nonce = r.u32();
        m.seq = r.u32();
        m.players = r.u8();
        m.clockHour = r.f32();
        m.name = r.str(kNameMax);
        if (m.players > kMaxPlayers || !clockOk(m.clockHour)) return false;
        break;
    default:
        return false;
    }
    // Trailing bytes mean a different layout: refuse rather than guess.
    if (!r.ok || r.i != r.n) return false;
    m.name = cleanName(m.name);
    m.event.text = cleanName(m.event.text, kTextMax);
    out = m;
    return true;
}

}  // namespace net
