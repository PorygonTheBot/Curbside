#pragma once

// Serverless LAN multiplayer (issue #6): the process-wide session the game
// talks to. Owns the real UDP sockets and wires them to a Node (session
// logic) and a Browser (host discovery). Nothing here runs, and no socket
// is opened, unless the player hosts, joins or opens the LAN menu, so
// single-player is untouched.

#include <functional>
#include <memory>

#include "net/node.h"

namespace net {

struct Lan {
    Node node;

    bool host(const string& name, string& err);
    // `address` is "a.b.c.d" or "a.b.c.d:port".
    bool join(const string& address, const string& name, string& err);
    void leave();
    // Discovery runs only while the LAN menu is open.
    void browse(bool on);
    const vector<HostInfo>& hosts() const { return browser.hosts(); }
    void update(const Avatar& me, float localClockHour);

    // Session clock in seconds (monotonic wall time by default; the
    // headless checks substitute a stepped clock). Networking keeps
    // running while the game is paused or in a menu.
    std::function<float()> clock;
    float now() const;
    // Port the host binds; tests use a spare one so a real game on the
    // same machine doesn't interfere.
    uint16_t hostPort = uint16_t(kPort);

private:
    std::unique_ptr<Socket> game, probe;
    Browser browser;
};

extern Lan lan;

}  // namespace net
