// Winsock UDP socket. POSIX twin: udp_posix.cpp.

#if defined(_WIN32)

#include "net/udp.h"

#include <winsock2.h>
#include <ws2tcpip.h>

namespace net {
namespace {

bool winsockReady() {
    static bool ok = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ok;
}

sockaddr_in toSockaddr(Address a) {
    sockaddr_in s{};
    s.sin_family = AF_INET;
    s.sin_port = htons(a.port);
    s.sin_addr.s_addr = htonl(a.ip);
    return s;
}

class WinUdp final : public Socket {
public:
    WinUdp(SOCKET s, uint16_t port) : s_(s), port_(port) {}
    ~WinUdp() override { closesocket(s_); }
    bool send(const vector<uint8_t>& bytes, Address to) override {
        sockaddr_in a = toSockaddr(to);
        return ::sendto(s_, reinterpret_cast<const char*>(bytes.data()), int(bytes.size()), 0,
                        reinterpret_cast<sockaddr*>(&a), sizeof a) != SOCKET_ERROR;
    }
    bool broadcast(const vector<uint8_t>& bytes, uint16_t port) override {
        return send(bytes, Address{0xffffffffu, port});
    }
    bool recv(vector<uint8_t>& bytes, Address& from) override {
        char buf[2048];
        for (int tries = 0; tries < 8; tries++) {
            sockaddr_in a{};
            int len = sizeof a;
            int n = ::recvfrom(s_, buf, sizeof buf, 0, reinterpret_cast<sockaddr*>(&a), &len);
            if (n != SOCKET_ERROR) {
                bytes.assign(reinterpret_cast<uint8_t*>(buf), reinterpret_cast<uint8_t*>(buf) + n);
                from = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
                return true;
            }
            int e = WSAGetLastError();
            if (e == WSAEWOULDBLOCK) return false;
            // WSAECONNRESET / WSAEMSGSIZE: one bad datagram, keep draining.
        }
        return false;
    }
    uint16_t localPort() const override { return port_; }

private:
    SOCKET s_;
    uint16_t port_;
};

}  // namespace

std::unique_ptr<Socket> openUdp(uint16_t port, string& err) {
    if (!winsockReady()) {
        err = "WINSOCK UNAVAILABLE";
        return nullptr;
    }
    SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        err = "NO NETWORK SOCKET";
        return nullptr;
    }
    u_long nonBlocking = 1;
    ioctlsocket(s, FIONBIO, &nonBlocking);
    BOOL yes = TRUE;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof yes);
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&yes), sizeof yes);
    // Without this, an ICMP port-unreachable from a vanished peer makes
    // every later recvfrom() fail with WSAECONNRESET.
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
    BOOL off = FALSE;
    DWORD ret = 0;
    WSAIoctl(s, SIO_UDP_CONNRESET, &off, sizeof off, nullptr, 0, &ret, nullptr, nullptr);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(port);
    if (::bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) == SOCKET_ERROR) {
        err = WSAGetLastError() == WSAEADDRINUSE ? "PORT " + std::to_string(port) + " IN USE" : "CAN'T OPEN PORT";
        closesocket(s);
        return nullptr;
    }
    sockaddr_in bound{};
    int len = sizeof bound;
    getsockname(s, reinterpret_cast<sockaddr*>(&bound), &len);
    return std::make_unique<WinUdp>(s, ntohs(bound.sin_port));
}

}  // namespace net

#endif  // _WIN32
