// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "server_discovery.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <memory>
#include <mutex>
#include <netdb.h>
#include <poll.h>
#include <set>
#include <stdexcept>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <arpa/inet.h>

// Shared bounded IPv4 transport for discovery and original gameplay connection.
// Internal implementation API; callers run blocking operations off the UI thread.
namespace bf::net::detail {
using Clock = std::chrono::steady_clock;
[[noreturn]] inline void fail(const std::string& message) { throw std::runtime_error("Network: " + message); }
struct Deadline {
    Clock::time_point end;
    const std::atomic_bool* cancelled;
    explicit Deadline(const DiscoveryOptions& options) : cancelled(options.cancelled) {
        if (options.timeout.count() <= 0 || options.timeout.count() > 60000 ||
            !options.maxServers || options.maxServers > 65536) fail("invalid query limits");
        end = Clock::now() + options.timeout;
    }
    void check() const {
        if (cancelled && cancelled->load(std::memory_order_relaxed)) fail("cancelled");
        if (Clock::now() >= end) fail("timed out");
    }
    int pollMilliseconds() const {
        check();
        return std::max(1, std::min(50, int(std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count())));
    }
};
struct Socket {
    int fd{-1};
    explicit Socket(int type) {
        fd = ::socket(AF_INET, type, 0);
        if (fd < 0) fail(std::string("cannot open socket: ") + std::strerror(errno));
        if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0) { ::close(fd); fd = -1; fail("cannot make socket nonblocking"); }
#ifdef SO_NOSIGPIPE
        int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes));
#endif
    }
    ~Socket() { if (fd >= 0) ::close(fd); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
};
inline void waitSocket(int fd, short events, const Deadline& deadline) {
    for (;;) {
        pollfd p{fd, events, 0};
        int n = ::poll(&p, 1, deadline.pollMilliseconds());
        if (n < 0) { if (errno == EINTR) continue; fail(std::string("socket wait failed: ") + std::strerror(errno)); }
        if (n && (p.revents & (events | POLLERR | POLLHUP))) return;
        if (n && (p.revents & POLLNVAL)) fail("socket closed unexpectedly");
    }
}
inline std::string addressText(const sockaddr_in& address) {
    char text[INET_ADDRSTRLEN]{};
    if (!inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text))) fail("invalid IPv4 address");
    return text;
}
inline sockaddr_in resolve(const Endpoint& endpoint, const Deadline& deadline) {
    deadline.check();
    if (!endpoint.port || endpoint.host.empty() || endpoint.host.size() > 253) fail("invalid host or port");
    for (unsigned char c : endpoint.host) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '.')) fail("invalid host name (IPv4 only)");
    }
    sockaddr_in result{}; result.sin_family = AF_INET; result.sin_port = htons(endpoint.port);
    if (inet_pton(AF_INET, endpoint.host.c_str(), &result.sin_addr) == 1) return result;
    // System getaddrinfo has no portable cancellation. Bound the caller's wait
    // and cap outstanding resolver threads, whose storage survives cancellation.
    struct Pending { std::mutex mutex; std::condition_variable changed; bool ready{}; int error{}; in_addr address{}; };
    static std::atomic_uint outstanding{0};
    unsigned value = outstanding.load();
    do { if (value >= 4) fail("too many pending hostname lookups"); }
    while (!outstanding.compare_exchange_weak(value, value + 1));
    auto pending = std::make_shared<Pending>();
    try {
        std::thread([host = endpoint.host, pending] {
            addrinfo hints{}; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
            addrinfo* info = nullptr;
            int error = getaddrinfo(host.c_str(), nullptr, &hints, &info);
            in_addr address{};
            if (!error && info && info->ai_addrlen >= sizeof(sockaddr_in))
                address = reinterpret_cast<sockaddr_in*>(info->ai_addr)->sin_addr;
            else if (!error) error = EAI_NONAME;
            if (info) freeaddrinfo(info);
            { std::lock_guard<std::mutex> lock(pending->mutex); pending->error = error; pending->address = address; pending->ready = true; }
            pending->changed.notify_all();
            outstanding.fetch_sub(1);
        }).detach();
    } catch (...) { outstanding.fetch_sub(1); throw; }
    std::unique_lock<std::mutex> lock(pending->mutex);
    while (!pending->ready) pending->changed.wait_for(lock, std::chrono::milliseconds(deadline.pollMilliseconds()));
    deadline.check();
    if (pending->error) fail("cannot resolve " + endpoint.host + ": " + gai_strerror(pending->error));
    result.sin_addr = pending->address;
    return result;
}
inline void connectSocket(int fd, const sockaddr_in& address, const Deadline& deadline) {
    if (::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0) return;
    if (errno != EINPROGRESS) fail(std::string("connect failed: ") + std::strerror(errno));
    waitSocket(fd, POLLOUT, deadline);
    int error = 0; socklen_t size = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) < 0) fail("cannot read connect result");
    if (error) fail(std::string("connect failed: ") + std::strerror(error));
}
inline void sendAll(int fd, std::string_view bytes, const Deadline& deadline) {
    while (!bytes.empty()) {
        waitSocket(fd, POLLOUT, deadline);
#ifdef MSG_NOSIGNAL
        ssize_t count = send(fd, bytes.data(), bytes.size(), MSG_NOSIGNAL);
#else
        ssize_t count = send(fd, bytes.data(), bytes.size(), 0);
#endif
        if (count < 0 && (errno == EINTR || errno == EWOULDBLOCK || errno == EAGAIN)) continue;
        if (count <= 0) fail(std::string("send failed: ") + std::strerror(errno));
        bytes.remove_prefix(size_t(count));
    }
}
inline ssize_t receive(int fd, void* output, size_t capacity, const Deadline& deadline) {
    for (;;) {
        waitSocket(fd, POLLIN, deadline);
        ssize_t count = recv(fd, output, capacity, 0);
        if (count >= 0) return count;
        if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)
            fail(std::string("receive failed: ") + std::strerror(errno));
    }
}

} // namespace bf::net::detail
