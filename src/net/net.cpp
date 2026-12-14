// Process-wide LAN session (issue #6).

#include "net/net.h"

#include <chrono>

#include "net/udp.h"

namespace net {

Lan lan;

float Lan::now() const {
    if (clock) return clock();
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
}

bool Lan::host(const string& name, string& err) {
    leave();
    game = openUdp(hostPort, err);
    if (!game) return false;
    node.host(game.get(), name, now());
    return true;
}

bool Lan::join(const string& address, const string& name, string& err) {
    Address at;
    if (!parseAddress(address, hostPort, at)) {
        err = "BAD ADDRESS";
        return false;
    }
    leave();
    game = openUdp(0, err);
    if (!game) return false;
    node.join(game.get(), at, name, now());
    return true;
}

void Lan::leave() {
    node.leave();
    game.reset();
}

void Lan::browse(bool on) {
    if (!on) {
        browser.stop();
        probe.reset();
        return;
    }
    if (browser.running()) return;
    string err;
    probe = openUdp(0, err);
    if (probe) browser.start(probe.get(), hostPort);
}

void Lan::update(const Avatar& me, float localClockHour) {
    float t = now();
    if (browser.running()) browser.update(t);
    if (!game) return;
    node.update(t, me, localClockHour);
    // The session ended on its own (host left / lost / rejected): release
    // the port. The node keeps its end notice for the game to collect.
    if (!node.active()) game.reset();
}

}  // namespace net
