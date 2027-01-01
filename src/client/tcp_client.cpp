#include "mc125/client/tcp_client.h"

#include "mc125/core/binary_io.h"
#include "mc125/protocol/protocol_29.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstring>
#include <utility>

namespace mc125::client {

namespace {

#ifdef _WIN32
struct winsock_guard {
    winsock_guard() noexcept {
        WSADATA wsa{};
        ok = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    }
    ~winsock_guard() {
        if (ok) {
            WSACleanup();
        }
    }
    bool ok{false};
};

bool ensure_winsock() noexcept {
    static const winsock_guard guard;
    return guard.ok;
}
#endif

}  // namespace

tcp_client::~tcp_client() {
    close_socket();
}

tcp_client::tcp_client(tcp_client&& other) noexcept
    : fd_(std::exchange(other.fd_, invalid_socket_)) {}

tcp_client& tcp_client::operator=(tcp_client&& other) noexcept {
    if (this != &other) {
        close_socket();
        fd_ = std::exchange(other.fd_, invalid_socket_);
    }
    return *this;
}

void tcp_client::shutdown_write() noexcept {
    if (fd_ != invalid_socket_) {
#ifdef _WIN32
        (void)::shutdown(static_cast<SOCKET>(fd_), SD_SEND);
#else
        (void)::shutdown(fd_, SHUT_WR);
#endif
    }
}

void tcp_client::close_socket() noexcept {
    if (fd_ != invalid_socket_) {
#ifdef _WIN32
        ::closesocket(static_cast<SOCKET>(fd_));
#else
        ::close(fd_);
#endif
        fd_ = invalid_socket_;
    }
}

bool tcp_client::connect_to(const std::string& host, std::uint16_t port) {
    close_socket();
#ifdef _WIN32
    if (!ensure_winsock()) {
        return false;
    }
#endif

    struct addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo* res = nullptr;
    const std::string port_str = std::to_string(port);
    if (::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0) {
        return false;
    }

    socket_handle_t connected_fd = invalid_socket_;
    for (const auto* p = res; p != nullptr; p = p->ai_next) {
#ifdef _WIN32
        const SOCKET sock = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sock == INVALID_SOCKET) continue;
        if (::connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) {
            connected_fd = static_cast<socket_handle_t>(sock);
            break;
        }
        ::closesocket(sock);
#else
        const int sock = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sock < 0) continue;
        if (::connect(sock, p->ai_addr, p->ai_addrlen) == 0) {
            connected_fd = sock;
            break;
        }
        ::close(sock);
#endif
    }
    ::freeaddrinfo(res);

    if (connected_fd == invalid_socket_) {
        return false;
    }
    fd_ = connected_fd;
    return true;
}


bool tcp_client::has_readable_data(int timeout_ms) const noexcept {
    if (fd_ == invalid_socket_) return false;
    fd_set read_fds;
    FD_ZERO(&read_fds);
#ifdef _WIN32
    FD_SET(static_cast<SOCKET>(fd_), &read_fds);
#else
    FD_SET(fd_, &read_fds);
#endif
    struct timeval tv{};
    const int clamped_ms = (timeout_ms < 0) ? 0 : timeout_ms;
    tv.tv_sec = clamped_ms / 1000;
    tv.tv_usec = (clamped_ms % 1000) * 1000;
#ifdef _WIN32
    const int ready = ::select(0, &read_fds, nullptr, nullptr, &tv);
#else
    const int ready = ::select(fd_ + 1, &read_fds, nullptr, nullptr, &tv);
#endif
#ifdef _WIN32
    return ready > 0 && FD_ISSET(static_cast<SOCKET>(fd_), &read_fds) != 0;
#else
    return ready > 0 && FD_ISSET(fd_, &read_fds) != 0;
#endif
}

bool tcp_client::send_all(const std::vector<std::uint8_t>& bytes) const {
    if (fd_ == invalid_socket_) return false;
    std::size_t sent = 0;
    while (sent < bytes.size()) {
#ifdef _WIN32
        const int n = ::send(
            static_cast<SOCKET>(fd_),
            reinterpret_cast<const char*>(bytes.data() + sent),
            static_cast<int>(bytes.size() - sent),
            0);
#else
        const ssize_t n = ::send(fd_, bytes.data() + sent, bytes.size() - sent, MSG_NOSIGNAL);
#endif
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

bool tcp_client::recv_exact(std::uint8_t* dst, std::size_t count) const {
    if (fd_ == invalid_socket_) return false;
    std::size_t received = 0;
    while (received < count) {
#ifdef _WIN32
        const int n = ::recv(
            static_cast<SOCKET>(fd_),
            reinterpret_cast<char*>(dst + received),
            static_cast<int>(count - received),
            0);
#else
        const ssize_t n = ::recv(fd_, dst + received, count - received, 0);
#endif
        if (n <= 0) return false;
        received += static_cast<std::size_t>(n);
    }
    return true;
}

std::optional<std::uint8_t> tcp_client::recv_u8() const {
    std::uint8_t b{0};
    if (!recv_exact(&b, 1)) return std::nullopt;
    return b;
}

std::optional<std::int16_t> tcp_client::recv_i16_be() const {
    std::uint8_t buf[2]{};
    if (!recv_exact(buf, sizeof(buf))) return std::nullopt;
    core::binary_reader r(buf, sizeof(buf));
    return r.read_i16_be();
}

std::optional<std::int32_t> tcp_client::recv_i32_be() const {
    std::uint8_t buf[4]{};
    if (!recv_exact(buf, sizeof(buf))) return std::nullopt;
    core::binary_reader r(buf, sizeof(buf));
    return r.read_i32_be();
}

std::optional<std::int64_t> tcp_client::recv_i64_be() const {
    std::uint8_t buf[8]{};
    if (!recv_exact(buf, sizeof(buf))) return std::nullopt;
    core::binary_reader r(buf, sizeof(buf));
    return r.read_i64_be();
}

std::optional<std::string> tcp_client::recv_java_utf16be(std::size_t max_chars) const {
    const auto len = recv_i16_be();
    if (!len || *len < 0 || static_cast<std::size_t>(*len) > max_chars) {
        return std::nullopt;
    }
    const std::size_t char_count = static_cast<std::size_t>(*len);
    std::vector<std::uint8_t> frame(2U + char_count * 2U);
    frame[0] = static_cast<std::uint8_t>((static_cast<std::uint16_t>(*len) >> 8U) & 0xFFU);
    frame[1] = static_cast<std::uint8_t>(static_cast<std::uint16_t>(*len) & 0xFFU);
    if (char_count > 0 && !recv_exact(frame.data() + 2U, char_count * 2U)) {
        return std::nullopt;
    }
    core::binary_reader r(frame);
    return r.read_java_utf16be(max_chars);
}

std::optional<ping_result> tcp_client::server_list_ping(
    const std::string& host, std::uint16_t port) {
    tcp_client client;
    if (!client.connect_to(host, port)) return std::nullopt;
    if (!client.send_all(protocol::encode_server_list_ping())) return std::nullopt;

    const auto id = client.recv_u8();
    if (!id || *id != static_cast<std::uint8_t>(protocol::packet_id::disconnect)) {
        return std::nullopt;
    }
    const auto raw = client.recv_java_utf16be(256);
    if (!raw) return std::nullopt;

    // MC 1.2.5 format: "motd§online§max" (section sign U+00A7 = 0xC2 0xA7 in UTF-8)
    const std::string sep = "\xC2\xA7";
    const auto last_sep = raw->rfind(sep);
    if (last_sep == std::string::npos || last_sep < sep.size()) return std::nullopt;
    const auto prev_sep = raw->rfind(sep, last_sep - sep.size());
    if (prev_sep == std::string::npos) return std::nullopt;

    ping_result res;
    res.motd = raw->substr(0, prev_sep);
    try {
        res.online_players = std::stoi(raw->substr(prev_sep + sep.size(), last_sep - (prev_sep + sep.size())));
        res.max_players = std::stoi(raw->substr(last_sep + sep.size()));
    } catch (...) {
        return std::nullopt;
    }
    return res;
}

}  // namespace mc125::client
