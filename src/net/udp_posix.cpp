// POSIX UDP socket (Linux, macOS). Winsock twin: udp_win.cpp.

#if !defined(_WIN32)

#include "net/udp.h"

#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace net {
namespace {

sockaddr_in toSockaddr(Address a) {
    sockaddr_in s{};
    s.sin_family = AF_INET;
    s.sin_port = htons(a.port);
    s.sin_addr.s_addr = htonl(a.ip);
    return s;
}

class PosixUdp final : public Socket {
public:
    explicit PosixUdp(int fd, uint16_t port) : fd_(fd), port_(port) {}
    ~PosixUdp() override { ::close(fd_); }
    bool send(const vector<uint8_t>& bytes, Address to) override {
        sockaddr_in a = toSockaddr(to);
        return ::sendto(fd_, bytes.data(), bytes.size(), 0, reinterpret_cast<sockaddr*>(&a), sizeof a) >= 0;
    }
    bool broadcast(const vector<uint8_t>& bytes, uint16_t port) override {
        return send(bytes, Address{0xffffffffu, port});
    }
    bool recv(vector<uint8_t>& bytes, Address& from) override {
        uint8_t buf[2048];
        sockaddr_in a{};
        socklen_t len = sizeof a;
        // Loop past transient errors (e.g. ICMP port-unreachable surfacing
        // as ECONNREFUSED on Linux) so one dead peer can't stall the drain.
        for (int tries = 0; tries < 8; tries++) {
            ssize_t n = ::recvfrom(fd_, buf, sizeof buf, 0, reinterpret_cast<sockaddr*>(&a), &len);
            if (n >= 0) {
                bytes.assign(buf, buf + n);
                from = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
                return true;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) return false;
        }
        return false;
    }
    uint16_t localPort() const override { return port_; }

private:
    int fd_;
    uint16_t port_;
};

}  // namespace

std::unique_ptr<Socket> openUdp(uint16_t port, string& err) {
    int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        err = "NO NETWORK SOCKET";
        return nullptr;
    }
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes);
#ifdef SO_NOSIGPIPE
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
#endif
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(port);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) < 0) {
        err = errno == EADDRINUSE ? "PORT " + std::to_string(port) + " IN USE" : "CAN'T OPEN PORT";
        ::close(fd);
        return nullptr;
    }
    sockaddr_in bound{};
    socklen_t len = sizeof bound;
    getsockname(fd, reinterpret_cast<sockaddr*>(&bound), &len);
    return std::make_unique<PosixUdp>(fd, ntohs(bound.sin_port));
}

}  // namespace net

#endif  // !_WIN32
