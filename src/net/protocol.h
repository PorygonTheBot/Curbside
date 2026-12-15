#pragma once

// LAN multiplayer wire format (issue #6). Pure data + codec: no sockets,
// no game types, so every byte path is covered by the headless checks.
//
// Every datagram starts with a 5-byte header:
//   'C' 'B'  protocol version  message type  sender slot (0 = not yet seated)
// All integers are little-endian; floats are IEEE-754 binary32. Decoding is
// strict: short, oversized, non-finite or out-of-range input is rejected
// whole, so a stray or hostile packet can never reach the simulation.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/math.h"

namespace net {

inline constexpr uint8_t kProtocol = 3;  // v3 (#28): Avatar.seat + EV_SEAT
inline constexpr int kPort = 47666;          // host game socket; also answers discovery
inline constexpr int kMaxPlayers = 8;        // slot 1 is always the host
inline constexpr float kStateHz = 20.f;      // unreliable snapshots per second
inline constexpr float kPeerTimeout = 8.f;   // host drops a silent client
inline constexpr float kHostTimeout = 10.f;  // client gives up on a silent host
inline constexpr float kResendEvery = .25f;  // reliable channel retry interval
inline constexpr size_t kNameMax = 16;
inline constexpr size_t kTextMax = 40;
inline constexpr int kJoints = 16;           // matches art/skeleton.h JOINTS
inline constexpr uint8_t kMaxVehicle = 13;   // Body enum TAXI..CONVERTIBLE (checked in game.cpp)
inline constexpr uint8_t kMaxTravel = 4;     // Travel enum BMX..MOTO
inline constexpr uint8_t kMaxPaint = 7;      // paint variant index

enum MsgType : uint8_t {
    MSG_STATE = 1,     // unreliable avatar snapshot (+ host clock)
    MSG_HELLO = 2,     // client -> host join request, retried until answered
    MSG_WELCOME = 3,   // host -> client: seat, clock, spawn point
    MSG_REJECT = 4,    // host -> client: full / wrong version
    MSG_EVENT = 5,     // reliable discrete event, acknowledged
    MSG_ACK = 6,
    MSG_BYE = 7,       // clean leave (host bye ends the session)
    MSG_DISCOVER = 8,  // client broadcast: any hosts out there?
    MSG_BEACON = 9,    // host reply to DISCOVER
};

enum RejectReason : uint8_t { REJECT_FULL = 1, REJECT_VERSION = 2 };

// Discrete gameplay/session events carried on the reliable channel.
enum EventKind : uint8_t {
    EV_JOIN = 1,      // slot joined (host-originated); text = name
    EV_LEAVE = 2,     // slot left or timed out (host-originated)
    EV_MOUNT = 3,     // changed ride; value = travel, extra = vehicle kind
    EV_BAIL = 4,      // crashed / wiped out
    EV_TRICK = 5,     // landed a line; value = points, text = trick name
    EV_SHOT = 6,      // fired; at = target point
    EV_HIT = 7,       // landed a hit on value = slot (0 = scenery/NPC)
    EV_SEAT = 8,      // took/left a passenger seat; value = 0 none, else driver slot; extra = seat
    EV_LAST = EV_SEAT,
};

// Avatar flags.
enum : uint8_t {
    AV_HIDDEN = 1,     // in a menu / garage / subway: don't draw
    AV_BRAKING = 2,
    AV_BURNOUT = 4,
    AV_RAGDOLL = 8,    // bones[] carries the wipeout ragdoll
    AV_ARMED = 16,     // arcade pistol out
    AV_PASSENGER = 32, // riding along: `seat` names the driver slot (issue #28)
};

// Passenger seats in another player's vehicle (issue #28). The driver slot
// is carried in Avatar::seat; these name where in that vehicle they sit.
enum Seat : uint8_t { SEAT_NONE = 0, SEAT_FRONT = 1, SEAT_PILLION = 2, SEAT_LAST = SEAT_PILLION };

// Everything a peer needs to draw another player exactly as they draw
// themselves: position, ride, and the trick/lean state that animates them.
struct Avatar {
    V p;
    float yaw = 0, speed = 0, pitch = 0, lean = 0, spin = 0, flip = 0, bar = 0, steer = 0, tuck = 0;
    float air = 0, grind = 0, pedal = 0, wheel = 0;
    uint8_t travel = 0;       // Travel enum: BMX, ON_FOOT, SKATE, DRIVER, MOTO
    uint8_t vehicleType = 0;  // Body kind when driving / riding a motorcycle
    uint8_t bike = 0;         // BMX frame choice 0..2
    uint8_t flags = 0;
    uint8_t paint = 0;        // car paint variant
    uint8_t seat = 0;         // AV_PASSENGER: driver slot carrying us; else 0
    std::array<V, kJoints> bones{};  // world-space ragdoll joints when AV_RAGDOLL
};

struct Event {
    uint8_t kind = 0;
    uint8_t origin = 0;  // slot that caused it
    int32_t value = 0, extra = 0;
    V at;
    string text;
};

struct Message {
    uint8_t type = 0;
    uint8_t from = 0;      // sender slot (0 while joining)
    uint32_t seq = 0;      // STATE: snapshot seq; EVENT/ACK: reliable seq; BEACON: host id
    uint32_t nonce = 0;    // HELLO/WELCOME/REJECT/DISCOVER/BEACON correlation
    uint8_t version = kProtocol;
    uint8_t slot = 0;      // WELCOME: assigned seat; STATE: whose avatar
    uint8_t reason = 0;    // REJECT
    uint8_t players = 0;   // BEACON
    float clockHour = 8;   // STATE (from host) / WELCOME / BEACON
    string name;           // HELLO / WELCOME (host name) / BEACON / STATE
    Avatar avatar;         // STATE, WELCOME (spawn = host avatar)
    Event event;           // EVENT
};

vector<uint8_t> encode(const Message& m);
// Returns false (leaving `out` untouched) for anything malformed.
bool decode(const uint8_t* data, size_t len, Message& out);
string cleanName(string name, size_t maxLen = kNameMax);

}  // namespace net
