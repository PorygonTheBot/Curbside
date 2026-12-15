// LAN session logic (issue #6). Transport-agnostic: see node.h.

#include "net/node.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>

namespace net {

// ---------------------------------------------------------------- helpers

string toString(Address a, bool withPort) {
    char buf[32];
    if (withPort)
        snprintf(buf, sizeof buf, "%u.%u.%u.%u:%u", (a.ip >> 24) & 255, (a.ip >> 16) & 255, (a.ip >> 8) & 255,
                 a.ip & 255, unsigned(a.port));
    else
        snprintf(buf, sizeof buf, "%u.%u.%u.%u", (a.ip >> 24) & 255, (a.ip >> 16) & 255, (a.ip >> 8) & 255,
                 a.ip & 255);
    return buf;
}

bool parseAddress(const string& text, uint16_t defaultPort, Address& out) {
    uint32_t parts[4] = {};
    int part = 0, digits = 0;
    uint32_t port = defaultPort;
    size_t i = 0;
    for (; i < text.size(); i++) {
        char c = text[i];
        if (c >= '0' && c <= '9') {
            parts[part] = parts[part] * 10 + uint32_t(c - '0');
            if (++digits > 3 || parts[part] > 255) return false;
        } else if (c == '.' && digits && part < 3) {
            part++;
            digits = 0;
        } else if (c == ':' && digits && part == 3) {
            break;
        } else {
            return false;
        }
    }
    if (part != 3 || !digits) return false;
    if (i < text.size()) {
        string p = text.substr(i + 1);
        if (p.empty() || p.size() > 5) return false;
        port = 0;
        for (char c : p) {
            if (c < '0' || c > '9') return false;
            port = port * 10 + uint32_t(c - '0');
        }
        if (port == 0 || port > 65535) return false;
    }
    out.ip = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
    out.port = uint16_t(port);
    return out.ip != 0;
}

uint32_t freshNonce() {
    static std::mt19937 rng([] {
        std::random_device rd;
        auto t = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count());
        return rd() ^ t;
    }());
    uint32_t n;
    do n = rng();
    while (n == 0);
    return n;
}

// ---------------------------------------------------------------- Blend

bool Blend::push(uint32_t seq, const Avatar& a, float now) {
    if (count && seq <= next.seq) return false;  // stale or duplicate
    prev = next;
    next = {a, seq, now};
    count = min(count + 1, 2);
    return true;
}

bool Blend::sample(float now, Avatar& out) const {
    if (!count) return false;
    out = next.a;
    if (count < 2) return true;
    // Play back one snapshot interval behind the newest packet: with
    // regular arrivals the motion is continuous, with a lost packet it
    // simply holds the last pose instead of guessing.
    float span = max(next.at - prev.at, 1e-3f);
    float t = limit((now - next.at) / span);
    const Avatar &a = prev.a, &b = next.a;
    if (a.travel != b.travel || len(b.p - a.p) > 12.f) return true;  // teleport / remount: snap
    out.p = mix(a.p, b.p, t);
    out.yaw = a.yaw + angleDiff(b.yaw, a.yaw) * t;
    // Rotations reset to zero on landing; only blend while continuous.
    auto rot = [&](float x, float y) { return abs(y - x) < 1.6f ? mix(x, y, t) : y; };
    out.spin = rot(a.spin, b.spin);
    out.flip = rot(a.flip, b.flip);
    out.bar = rot(a.bar, b.bar);
    out.pitch = rot(a.pitch, b.pitch);
    out.lean = rot(a.lean, b.lean);
    out.pedal = rot(a.pedal, b.pedal);
    out.wheel = rot(a.wheel, b.wheel);
    out.speed = mix(a.speed, b.speed, t);
    out.steer = mix(a.steer, b.steer, t);
    out.tuck = mix(a.tuck, b.tuck, t);
    out.air = mix(a.air, b.air, t);
    out.grind = mix(a.grind, b.grind, t);
    if ((a.flags & AV_RAGDOLL) && (b.flags & AV_RAGDOLL))
        for (int i = 0; i < kJoints; i++) out.bones[size_t(i)] = mix(a.bones[size_t(i)], b.bones[size_t(i)], t);
    return true;
}

// ---------------------------------------------------------------- NpcPair

bool NpcPair::push(uint32_t gen, std::map<uint16_t, Npc>&& ents, float now) {
    if (count && gen <= seq) return false;  // stale or duplicate generation
    prev = std::move(next);
    next.ents = std::move(ents);
    next.at = now;
    seq = gen;
    count = min(count + 1, 2);
    return true;
}

bool NpcPair::sample(float now, Npc& out, uint16_t id) const {
    if (!count) return false;
    auto inNext = next.ents.find(id);
    if (inNext == next.ents.end()) return false;
    out = inNext->second;
    if (count < 2) return true;
    auto inPrev = prev.ents.find(id);
    if (inPrev == prev.ents.end()) return true;
    const Npc &a = inPrev->second, &b = inNext->second;
    if (a.kind != b.kind || len(b.p - a.p) > 12.f) return true;  // recycled/teleport: snap
    float span = max(next.at - prev.at, 1e-3f);
    float t = limit((now - next.at) / span);
    out.p = mix(a.p, b.p, t);
    out.yaw = a.yaw + angleDiff(b.yaw, a.yaw) * t;
    out.speed = mix(a.speed, b.speed, t);
    out.wheel = mix(a.wheel, b.wheel, t);
    // Flags, paint and door state are discrete: the newest generation wins.
    return true;
}

// ---------------------------------------------------------------- Window

vector<Event> Node::Window::accept(uint32_t seq, const Event& e) {
    vector<Event> ready;
    if (seq < next) return ready;  // duplicate of something delivered
    // A sender that skipped ahead (its backlog overflowed) can't be waited
    // for forever: give up on the gap rather than stall the stream.
    if (seq - next > 512) {
        held.clear();
        next = seq;
    }
    held.emplace(seq, e);
    for (auto it = held.find(next); it != held.end(); it = held.find(next)) {
        ready.push_back(it->second);
        held.erase(it);
        next++;
    }
    return ready;
}

// ---------------------------------------------------------------- Node

void Node::host(Socket* socket, const string& name, float now) {
    *this = Node{};
    socket_ = socket;
    role_ = HOST;
    slot_ = 1;
    nonce_ = freshNonce();  // host session id, advertised in beacons
    name_ = cleanName(name).empty() ? "HOST" : cleanName(name);
    peers_[1].present = true;
    peers_[1].name = name_;
    now_ = started_ = now;
    status_ = "HOSTING   /   " + name_;
}

void Node::join(Socket* socket, Address hostAt, const string& name, float now) {
    *this = Node{};
    socket_ = socket;
    role_ = JOINING;
    name_ = cleanName(name).empty() ? "PLAYER" : cleanName(name);
    nonce_ = freshNonce();
    Link h;
    h.at = hostAt;
    h.slot = 1;
    h.lastHeard = now;
    links_.push_back(h);
    now_ = started_ = now;
    status_ = "JOINING   " + toString(hostAt, hostAt.port != kPort);
}

void Node::leave() {
    if (role_ == HOST || role_ == CLIENT) {
        Message bye;
        bye.type = MSG_BYE;
        // UDP: say it three times rather than wait for an ack nobody reads.
        for (int i = 0; i < 3; i++)
            for (auto& l : links_) sendTo(bye, l.at);
    }
    *this = Node{};
}

void Node::end(const string& why) {
    role_ = OFF;
    slot_ = 0;
    links_.clear();
    for (auto& p : peers_) p = Peer{};
    ended_ = true;
    endWhy_ = why;
    status_ = why;
    spawnReady_ = false;
    npcs_.clear();
    npcIn_ = NpcAssembly{};
    npcWorld_.clear();
}

int Node::players() const {
    int n = 0;
    for (const auto& p : peers_) n += p.present;
    return n;
}

vector<string> Node::roster() const {
    vector<string> out;
    for (int s = 1; s <= kMaxPlayers; s++)
        if (peers_[size_t(s)].present) out.push_back(peers_[size_t(s)].name + (s == slot_ ? " (YOU)" : ""));
    return out;
}

bool Node::sample(int slot, float now, Avatar& out) const {
    if (slot < 1 || slot > kMaxPlayers || slot == slot_) return false;
    const Peer& p = peers_[size_t(slot)];
    return p.present && p.blend.sample(now, out);
}

vector<Event> Node::takeEvents() {
    vector<Event> out;
    out.swap(inbox_);
    return out;
}

bool Node::takeSpawn(Avatar& spawn) {
    if (!spawnReady_) return false;
    spawnReady_ = false;
    spawn = spawn_;
    return true;
}

bool Node::takeEnded(string& why) {
    if (!ended_) return false;
    ended_ = false;
    why = endWhy_;
    return true;
}

Node::Link* Node::linkAt(Address a) {
    for (auto& l : links_)
        if (l.at == a) return &l;
    return nullptr;
}

void Node::sendTo(const Message& m, Address to) {
    if (!socket_) return;
    Message out = m;
    out.from = uint8_t(slot_);
    socket_->send(encode(out), to);
}

Message Node::stateOf(const Avatar& a, int slot, uint32_t seq) const {
    Message m;
    m.type = MSG_STATE;
    m.seq = seq;
    m.slot = uint8_t(slot);
    m.clockHour = limit(clock_, 0.f, 23.999f);
    m.name = peers_[size_t(slot)].name;
    m.avatar = a;
    return m;
}

void Node::queue(Link& link, const Event& e) {
    Message m;
    m.type = MSG_EVENT;
    m.from = uint8_t(slot_);
    m.seq = link.nextSeq++;
    m.event = e;
    Pending p{m.seq, encode(m), now_};
    if (socket_) socket_->send(p.bytes, link.at);
    link.pending.push_back(std::move(p));
    // A peer that never acks is about to time out anyway; cap the backlog.
    while (link.pending.size() > 256) link.pending.pop_front();
}

void Node::send(Event e) {
    if (!online()) return;
    e.origin = uint8_t(slot_);
    if (e.kind == EV_JOIN || e.kind == EV_LEAVE) return;  // host-originated only
    for (auto& l : links_) queue(l, e);
}

void Node::deliver(Link& from, const Event& e) {
    (void)from;
    inbox_.push_back(e);
}

void Node::seat(Link& link, const string& peerName, float now) {
    int slot = 0;
    for (int s = 2; s <= kMaxPlayers && !slot; s++)
        if (!peers_[size_t(s)].present) slot = s;
    link.slot = slot;
    link.lastHeard = now;
    Peer& p = peers_[size_t(slot)];
    p = Peer{};
    p.present = true;
    p.name = peerName.empty() ? "PLAYER " + std::to_string(slot) : peerName;
    p.lastHeard = now;
}

void Node::drop(size_t index, bool announce) {
    Link gone = links_[index];
    links_.erase(links_.begin() + long(index));
    if (!gone.slot) return;
    string who = peers_[size_t(gone.slot)].name;
    peers_[size_t(gone.slot)] = Peer{};
    if (!announce) return;
    Event e;
    e.kind = EV_LEAVE;
    e.origin = uint8_t(gone.slot);
    e.text = who;
    inbox_.push_back(e);
    for (auto& l : links_) queue(l, e);
}

void Node::update(float now, const Avatar& me, float localClockHour) {
    now_ = now;
    me_ = me;
    if (role_ == OFF || !socket_) return;
    if (role_ == HOST) clock_ = fmodf(fmodf(localClockHour, 24.f) + 24.f, 24.f);

    vector<uint8_t> bytes;
    Address from;
    for (int guard = 0; guard < 512 && role_ != OFF && socket_->recv(bytes, from); guard++) {
        Message m;
        if (decode(bytes.data(), bytes.size(), m)) handle(m, from, now);
    }
    if (role_ == OFF) return;

    if (role_ == JOINING) {
        if (now - lastHello_ >= .5f) {
            lastHello_ = now;
            Message hello;
            hello.type = MSG_HELLO;
            hello.nonce = nonce_;
            hello.name = name_;
            sendTo(hello, links_[0].at);
        }
        if (now - started_ > 6.f) end("NO HOST AT " + toString(links_[0].at, links_[0].at.port != kPort));
        return;
    }

    // Reliable channel: resend anything still unacknowledged.
    for (auto& l : links_)
        for (auto& p : l.pending)
            if (now - p.sentAt >= kResendEvery) {
                p.sentAt = now;
                socket_->send(p.bytes, l.at);
            }

    if (role_ == HOST) {
        for (size_t i = links_.size(); i-- > 0;)
            if (now - links_[i].lastHeard > kPeerTimeout) drop(i, true);
    } else if (now - links_[0].lastHeard > kHostTimeout) {
        end("HOST LOST   /   SINGLE PLAYER");
        return;
    }

    if (now - lastState_ >= 1.f / kStateHz - 1e-4f) {
        lastState_ = now;
        Message m = stateOf(me, slot_, ++stateSeq_);
        for (auto& l : links_) sendTo(m, l.at);
    }
    // Shared world: the host cuts a fresh NPC generation at 10 Hz. Each
    // client gets only the entities near where the host last saw them,
    // so the host's uplink stays at a few KB/s instead of the whole pool.
    if (role_ == HOST && !npcWorld_.empty() && now - lastNpc_ >= 1.f / kNpcHz - 1e-4f) {
        lastNpc_ = now;
        sendNpcWorld(now);
    }
}

void Node::sendNpcWorld(float) {
    ++npcSeq_;
    if (!npcSeq_) ++npcSeq_;  // generation 0 means "nothing received"
    for (auto& link : links_) {
        // Relevance centre: the last snapshot this client sent us. A
        // client we have never heard from gets the whole world (it is
        // joining beside the host, so the host's own position centres it).
        V centre = me_.p;
        Avatar seen;
        if (peers_[size_t(link.slot)].blend.sample(now_, seen)) centre = seen.p;
        struct Ranked {
            float dist;
            const Npc* npc;
        };
        vector<Ranked> near;
        near.reserve(npcWorld_.size());
        for (const auto& n : npcWorld_) {
            float d = len(n.p - centre);
            // Cars (draw range 157 m) are kept well past their draw radius
            // so one travels in before it pops; peds draw at 58 m.
            float range = n.kind >= 0 ? 240.f : 130.f;
            if (d <= range) near.push_back({d, &n});
        }
        std::sort(near.begin(), near.end(), [](const Ranked& a, const Ranked& b) { return a.dist < b.dist; });
        // Nearest-first ordering also caps the work if the pool ever
        // outgrows the chunk budget: far entities simply ride the next
        // generation, which is at most a tenth of a second later.
        size_t cap = size_t(Message::kNpcChunk) * 64;
        if (near.size() > cap) near.resize(cap);
        if (near.empty()) continue;
        int chunks = int((near.size() + Message::kNpcChunk - 1) / Message::kNpcChunk);
        for (int c = 0; c < chunks; c++) {
            Message m;
            m.type = MSG_NPC;
            m.seq = npcSeq_;
            m.chunk = uint8_t(c);
            m.chunks = uint8_t(chunks);
            for (int i = c * Message::kNpcChunk; i < (c + 1) * Message::kNpcChunk && i < int(near.size()); i++)
                m.npcs.push_back(*near[size_t(i)].npc);
            sendTo(m, link.at);
        }
    }
}

void Node::feedNpcChunk(const Message& m, float now) {
    // Assemble a generation; apply it only whole, so clients never see a
    // half-updated crowd. A newer generation's first chunk abandons any
    // older partial assembly (the old world keeps blending meanwhile).
    if (m.seq < npcIn_.gen) return;
    if (m.seq != npcIn_.gen || m.chunks != npcIn_.chunks) {
        npcIn_ = NpcAssembly{};
        npcIn_.gen = m.seq;
        npcIn_.chunks = m.chunks;
    }
    if (npcIn_.parts.count(m.chunk)) return;  // duplicate chunk
    npcIn_.parts.emplace(m.chunk, m.npcs);
    for (const auto& n : m.npcs) npcIn_.ents[n.id] = n;
    if (npcIn_.parts.size() < npcIn_.chunks) return;
    npcs_.push(m.seq, std::move(npcIn_.ents), now);
    npcIn_ = NpcAssembly{};
}

void Node::handle(const Message& m, Address from, float now) {
    if (role_ == HOST)
        hostHandle(m, from, now);
    else
        clientHandle(m, from, now);
}

void Node::hostHandle(const Message& m, Address from, float now) {
    if (m.type == MSG_DISCOVER) {
        Message b;
        b.type = MSG_BEACON;
        b.nonce = m.nonce;
        b.seq = nonce_;
        b.players = uint8_t(players());
        b.clockHour = limit(clock_, 0.f, 23.999f);
        b.name = name_;
        sendTo(b, from);
        return;
    }
    Link* link = linkAt(from);
    if (m.type == MSG_HELLO) {
        if (link && link->nonce == m.nonce) {
            // Our welcome was lost; say it again.
        } else {
            if (link) drop(size_t(link - links_.data()), true);  // same address, restarted game
            Message no;
            no.type = MSG_REJECT;
            no.nonce = m.nonce;
            if (m.version != kProtocol) no.reason = REJECT_VERSION;
            else if (players() >= kMaxPlayers) no.reason = REJECT_FULL;
            if (no.reason) {
                sendTo(no, from);
                return;
            }
            Link fresh;
            fresh.at = from;
            fresh.nonce = m.nonce;
            seat(fresh, m.name, now);
            links_.push_back(fresh);
            link = &links_.back();
            // Tell everyone else, and bring the newcomer up to date.
            Event joined;
            joined.kind = EV_JOIN;
            joined.origin = uint8_t(link->slot);
            joined.text = peers_[size_t(link->slot)].name;
            inbox_.push_back(joined);
            int newcomer = link->slot;
            for (auto& l : links_)
                if (l.slot != newcomer) queue(l, joined);
            link = linkAt(from);
            for (int s = 1; s <= kMaxPlayers; s++)
                if (s != newcomer && peers_[size_t(s)].present) {
                    Event e;
                    e.kind = EV_JOIN;
                    e.origin = uint8_t(s);
                    e.text = peers_[size_t(s)].name;
                    queue(*link, e);
                }
        }
        Message w;
        w.type = MSG_WELCOME;
        w.nonce = m.nonce;
        w.slot = uint8_t(link->slot);
        w.clockHour = limit(clock_, 0.f, 23.999f);
        w.name = name_;
        w.avatar = me_;  // the client spawns beside the host
        sendTo(w, from);
        link->lastHeard = now;
        return;
    }
    if (!link) return;  // strangers only get to say hello
    link->lastHeard = now;
    switch (m.type) {
    case MSG_STATE: {
        if (m.slot != link->slot) return;  // no speaking for other seats
        Peer& p = peers_[size_t(link->slot)];
        if (!p.blend.push(m.seq, m.avatar, now)) return;
        p.lastHeard = now;
        if (!m.name.empty()) p.name = m.name;
        Address origin = from;
        for (auto& l : links_)
            if (l.at != origin) sendTo(m, l.at);
        return;
    }
    case MSG_EVENT: {
        Message ack;
        ack.type = MSG_ACK;
        ack.seq = m.seq;
        sendTo(ack, from);
        Address origin = from;
        int slot = link->slot;
        for (Event e : link->seen.accept(m.seq, m.event)) {
            if (e.kind == EV_JOIN || e.kind == EV_LEAVE) continue;  // host-originated only
            e.origin = uint8_t(slot);
            deliver(*linkAt(origin), e);
            for (auto& l : links_)
                if (l.at != origin) queue(l, e);
        }
        return;
    }
    case MSG_ACK: {
        auto& q = link->pending;
        q.erase(std::remove_if(q.begin(), q.end(), [&](const Pending& p) { return p.seq == m.seq; }), q.end());
        return;
    }
    case MSG_NPC:
        return;  // the host is the only sender; clients never originate NPCs
    case MSG_BYE:
        drop(size_t(link - links_.data()), true);
        return;
    default:
        return;
    }
}

void Node::clientHandle(const Message& m, Address from, float now) {
    if (links_.empty() || from != links_[0].at) return;  // only the host speaks to us
    Link& host = links_[0];
    if (role_ == JOINING) {
        if (m.type == MSG_REJECT && m.nonce == nonce_) {
            end(m.reason == REJECT_FULL ? "GAME IS FULL" : "DIFFERENT GAME VERSION");
            return;
        }
        if (m.type != MSG_WELCOME || m.nonce != nonce_) return;
        role_ = CLIENT;
        slot_ = m.slot;
        clock_ = m.clockHour;
        host.lastHeard = now;
        peers_[1].present = true;
        peers_[1].name = m.name.empty() ? "HOST" : m.name;
        peers_[size_t(slot_)].present = true;
        peers_[size_t(slot_)].name = name_;
        spawn_ = m.avatar;
        spawnReady_ = true;
        status_ = "IN " + peers_[1].name + "'S GAME";
        return;
    }
    host.lastHeard = now;
    switch (m.type) {
    case MSG_STATE: {
        int s = m.slot;
        if (s == slot_) return;
        Peer& p = peers_[size_t(s)];
        if (s == 1) {
            clock_ = m.clockHour;
            p.present = true;
        }
        if (!p.present) return;  // wait for the reliable JOIN before drawing them
        if (!p.blend.push(m.seq, m.avatar, now)) return;
        p.lastHeard = now;
        if (!m.name.empty()) p.name = m.name;
        return;
    }
    case MSG_EVENT: {
        Message ack;
        ack.type = MSG_ACK;
        ack.seq = m.seq;
        sendTo(ack, from);
        for (const Event& e : host.seen.accept(m.seq, m.event)) {
            if (e.kind == EV_JOIN) {
                if (e.origin == slot_) continue;
                Peer& p = peers_[size_t(e.origin)];
                p = Peer{};
                p.present = true;
                p.name = e.text.empty() ? "PLAYER" : e.text;
            } else if (e.kind == EV_LEAVE) {
                if (e.origin == slot_ || e.origin == 1) continue;
                peers_[size_t(e.origin)] = Peer{};
            }
            deliver(host, e);
        }
        return;
    }
    case MSG_ACK: {
        auto& q = host.pending;
        q.erase(std::remove_if(q.begin(), q.end(), [&](const Pending& p) { return p.seq == m.seq; }), q.end());
        return;
    }
    case MSG_NPC:
        feedNpcChunk(m, now);
        return;
    case MSG_BYE:
        end("HOST LEFT   /   SINGLE PLAYER");
        return;
    default:
        return;
    }
}

// ---------------------------------------------------------------- Browser

void Browser::start(Socket* socket, uint16_t hostPort) {
    socket_ = socket;
    port_ = hostPort;
    nonce_ = freshNonce();
    lastProbe_ = -1e9f;
    hosts_.clear();
}

void Browser::update(float now) {
    if (!socket_) return;
    vector<uint8_t> bytes;
    Address from;
    for (int guard = 0; guard < 256 && socket_->recv(bytes, from); guard++) {
        Message m;
        if (!decode(bytes.data(), bytes.size(), m) || m.type != MSG_BEACON || m.nonce != nonce_) continue;
        // The same host can answer on loopback and on the LAN: keep one
        // entry per host session, preferring the LAN address (it's what
        // other machines would use too).
        auto same = std::find_if(hosts_.begin(), hosts_.end(), [&](const HostInfo& h) { return h.id == m.seq; });
        HostInfo info{from, m.name, m.players, m.clockHour, now, m.seq};
        if (same == hosts_.end())
            hosts_.push_back(info);
        else if (same->at == from || same->at.ip == kLoopback)
            *same = info;
        else
            same->seen = now;
    }
    hosts_.erase(std::remove_if(hosts_.begin(), hosts_.end(), [&](const HostInfo& h) { return now - h.seen > 3.5f; }),
                 hosts_.end());
    if (now - lastProbe_ >= 1.f) {
        lastProbe_ = now;
        Message probe;
        probe.type = MSG_DISCOVER;
        probe.nonce = nonce_;
        auto bytes = encode(probe);
        socket_->broadcast(bytes, port_);
        socket_->send(bytes, Address{kLoopback, port_});
    }
}

}  // namespace net
