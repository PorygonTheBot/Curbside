#pragma once

// Real UDP sockets for the LAN session (POSIX in udp_posix.cpp, Winsock in
// udp_win.cpp). Non-blocking, IPv4, broadcast enabled. Port 0 binds an
// ephemeral port. The game socket is bound exclusively so two hosts on one
// machine can't silently split each other's traffic.

#include <memory>
#include <string>

#include "net/node.h"

namespace net {

std::unique_ptr<Socket> openUdp(uint16_t port, string& err);

}  // namespace net
