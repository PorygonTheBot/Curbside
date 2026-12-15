#pragma once

// LAN session logic (issue #6): one Node per process, either hosting or a
// client. It talks to the network only through the tiny Socket interface,
// so the headless checks drive two or more nodes over an in-memory network
// (with packet loss) as well as over real loopback UDP.
//
// Topology: star. Clients send to the host; the host relays every player's
// snapshot and events to everyone else, so clients never need each other's
// addresses (works through any LAN, no mesh, no NAT tricks).
//
// Channels:
//  * STATE  unreliable, 20 Hz, sequenced; stale/out-of-order is dropped and
//           receivers interpolate between the two newest snapshots.
//  * EVENT  reliable and ordered: resent every 250 ms until ACKed, then
//           delivered exactly once, in send order, per link. Join/leave,
//           mount changes, bails, landed tricks, shots and hits.
//
// Authority: the host owns seats (slot 1 = host, 2..8 = clients), the
// session clock (time of day) and the spawn point (next to the host).
// Host exit or silence drops clients back to single-player.
//
// Shared world (protocol v4): the host is also authoritative for every
// NPC — traffic, parked cars, police, ambulances and pedestrians. The
// game hands the host's street to Node::setNpcs each tick; the host axes
// a fresh generation of MSG_NPC chunks (10 Hz, relevance-filtered per
// client against that player's last known position)
// client against that player's last known position) and clients keep
// the newest two complete generations in a pair of NpcBlends, sampled
// exactly like player Blend. Client-local street simulation is the
// game's business: it must stay off while a client is seated.

#include <array>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "net/protocol.h"

namespace net {

struct Address {
    uint32_t ip = 0;    // IPv4, host byte order
    uint16_t port = 0;  // host byte order
    bool operator==(const Address& o) const { return ip == o.ip && port == o.port; }
    bool operator!=(const Address& o) const { return !(*this == o); }
};

inline constexpr uint32_t kLoopback = 0x7f000001u;

string toString(Address a, bool withPort = true);
// Accepts "a.b.c.d" or "a.b.c.d:port"; rejects anything else.
bool parseAddress(const string& text, uint16_t defaultPort, Address& out);

struct Socket {
    virtual ~Socket() = default;
    virtual bool send(const vector<uint8_t>& bytes, Address to) = 0;
    virtual bool broadcast(const vector<uint8_t>& bytes, uint16_t port) = 0;
    // Non-blocking: false when nothing is waiting.
    virtual bool recv(vector<uint8_t>& bytes, Address& from) = 0;
    virtual uint16_t localPort() const = 0;
};

// Two-snapshot interpolation, rendered slightly in the past so motion stays
// smooth through jitter and the odd lost packet.
struct Blend {
    static constexpr float kDelay = .1f;
    struct Snap {
        Avatar a;
        uint32_t seq = 0;
        float at = 0;
    };
    Snap prev, next;
    int count = 0;
    bool push(uint32_t seq, const Avatar& a, float now);
    bool sample(float now, Avatar& out) const;
    void clear() { *this = Blend{}; }
};

struct Peer {
    bool present = false;
    string name;
    Blend blend;
    float lastHeard = -1e9f;
};

// Two-generation interpolation for the shared NPC world, keyed by the
// host's stable pool indices. Sampled with the same 100 ms delay and
// teleport snap as player Blend, so crowds glide through packet loss
// instead of jittering. Entities missing from a generation are absent:
// the game parks their pool slot, exactly like a recycled street car.
struct NpcBlend {
    float at = 0;
    std::map<uint16_t, Npc> ents;
};
struct NpcPair {
    NpcBlend prev, next;  // next = newest complete generation
    uint32_t seq = 0;     // generation of `next` (0 = nothing received)
    int count = 0;
    bool push(uint32_t gen, std::map<uint16_t, Npc>&& ents, float now);
    bool sample(float now, Npc& out, uint16_t id) const;
    void clear() { *this = NpcPair{}; }
};

struct HostInfo {
    Address at;
    string name;
    int players = 0;
    float clockHour = 8;
    float seen = 0;
    uint32_t id = 0;  // host session id
};

class Node {
public:
    enum Role { OFF, HOST, JOINING, CLIENT };

    // The node does not own the socket; the caller keeps it alive.
    void host(Socket* socket, const string& name, float now);
    void join(Socket* socket, Address hostAt, const string& name, float now);
    void leave();
    // Drain the socket, run timers, send this tick's snapshot.
    void update(float now, const Avatar& me, float localClockHour);
    // Host: hand over this tick's authoritative NPC world (the game
    // rebuilds the vector every frame). Clients ignore it: the host's
    // generations arrive on MSG_NPC instead.
    void setNpcs(const vector<Npc>& world) { npcWorld_ = world; }
    // True on a client that renders (and collides with) the host's world
    // instead of simulating its own.
    bool followsHostWorld() const { return role_ == CLIENT; }
    // Client: the interpolated NPC with this host id, if it is in range.
    bool sampleNpc(uint16_t id, float now, Npc& out) const { return npcs_.sample(now, out, id); }
    const std::map<uint16_t, Npc>& npcs() const { return npcs_.next.ents; }
    uint32_t npcGeneration() const { return npcs_.seq; }
    // Queue a reliable event from this player to everyone else.
    void send(Event e);

    Role role() const { return role_; }
    bool active() const { return role_ != OFF; }
    bool online() const { return role_ == HOST || role_ == CLIENT; }
    int slot() const { return slot_; }
    const string& name() const { return name_; }
    float clockHour() const { return clock_; }
    // True on clients that follow the host's time of day.
    bool followsHostClock() const { return role_ == CLIENT; }
    const string& status() const { return status_; }
    int players() const;
    const Peer& peer(int slot) const { return peers_[size_t(slot)]; }
    bool sample(int slot, float now, Avatar& out) const;
    vector<string> roster() const;

    // One-shot notifications for the game.
    vector<Event> takeEvents();
    bool takeSpawn(Avatar& spawn);     // client: just seated next to the host
    bool takeEnded(string& why);       // session ended (host left, lost, rejected)

    uint32_t helloNonce() const { return nonce_; }

private:
    struct Pending {
        uint32_t seq = 0;
        vector<uint8_t> bytes;
        float sentAt = -1e9f;
    };
    // In-order, exactly-once delivery of one link's reliable stream.
    struct Window {
        uint32_t next = 1;
        std::map<uint32_t, Event> held;
        // Accepts a just-received event; returns the events now deliverable.
        vector<Event> accept(uint32_t seq, const Event& e);
    };
    struct Link {
        Address at;
        int slot = 0;
        uint32_t nonce = 0;
        float lastHeard = 0;
        uint32_t nextSeq = 1;
        std::deque<Pending> pending;
        Window seen;
    };

    void handle(const Message& m, Address from, float now);
    void hostHandle(const Message& m, Address from, float now);
    void clientHandle(const Message& m, Address from, float now);
    void sendNpcWorld(float now);       // host: cut + send one generation per client
    void feedNpcChunk(const Message& m, float now);  // client: assemble a generation
    void deliver(Link& link, const Event& e);
    void queue(Link& link, const Event& e);
    void seat(Link& link, const string& peerName, float now);
    void drop(size_t linkIndex, bool announce);
    void end(const string& why);
    void sendTo(const Message& m, Address to);
    Message stateOf(const Avatar& a, int slot, uint32_t seq) const;
    Link* linkAt(Address a);

    Socket* socket_ = nullptr;
    Role role_ = OFF;
    int slot_ = 0;
    string name_;
    string status_;
    float clock_ = 8;
    float now_ = 0, started_ = 0, lastState_ = -1e9f, lastHello_ = -1e9f, lastNpc_ = -1e9f;
    uint32_t nonce_ = 0, stateSeq_ = 0, npcSeq_ = 0;
    Avatar me_;
    vector<Npc> npcWorld_;  // host side: this tick's authoritative world
    NpcPair npcs_;          // client side: blended shared world
    // Client side: the generation currently being assembled chunk by chunk.
    struct NpcAssembly {
        uint32_t gen = 0;
        uint8_t chunks = 0;
        std::map<uint8_t, vector<Npc>> parts;
        std::map<uint16_t, Npc> ents;
    } npcIn_;
    vector<Link> links_;  // host: one per client; client: [0] = host
    std::array<Peer, kMaxPlayers + 1> peers_{};
    vector<Event> inbox_;
    bool spawnReady_ = false, ended_ = false;
    Avatar spawn_;
    string endWhy_;
};

// Finds hosts by broadcasting DISCOVER once a second; hosts answer with a
// BEACON. Also probes 127.0.0.1 so a second copy on the same PC is found.
class Browser {
public:
    void start(Socket* socket, uint16_t hostPort = uint16_t(kPort));
    void stop() { socket_ = nullptr; }
    void update(float now);
    bool running() const { return socket_ != nullptr; }
    const vector<HostInfo>& hosts() const { return hosts_; }

private:
    Socket* socket_ = nullptr;
    uint16_t port_ = uint16_t(kPort);
    uint32_t nonce_ = 0;
    float lastProbe_ = -1e9f;
    vector<HostInfo> hosts_;
};

uint32_t freshNonce();

}  // namespace net
