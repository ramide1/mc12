#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mc125::client {

struct ping_result {
    std::string motd;
    std::int32_t online_players{0};
    std::int32_t max_players{0};
};

class tcp_client {
public:
    tcp_client() = default;
    ~tcp_client();

    tcp_client(const tcp_client&) = delete;
    tcp_client& operator=(const tcp_client&) = delete;
    tcp_client(tcp_client&& other) noexcept;
    tcp_client& operator=(tcp_client&& other) noexcept;

    [[nodiscard]] bool connect_to(const std::string& host, std::uint16_t port);
    void close_socket() noexcept;
    void shutdown_write() noexcept;
    [[nodiscard]] bool is_connected() const noexcept { return fd_ != invalid_socket_; }

    [[nodiscard]] bool has_readable_data(int timeout_ms = 0) const noexcept;
    [[nodiscard]] bool send_all(const std::vector<std::uint8_t>& bytes) const;
    [[nodiscard]] bool recv_exact(std::uint8_t* dst, std::size_t count) const;
    [[nodiscard]] std::optional<std::uint8_t> recv_u8() const;
    [[nodiscard]] std::optional<std::int16_t> recv_i16_be() const;
    [[nodiscard]] std::optional<std::int32_t> recv_i32_be() const;
    [[nodiscard]] std::optional<std::int64_t> recv_i64_be() const;
    [[nodiscard]] std::optional<std::string> recv_java_utf16be(std::size_t max_chars = 32767) const;

    // Sends 0xFE server list ping and parses 0xFF "motd§online§max" response.
    [[nodiscard]] static std::optional<ping_result> server_list_ping(
        const std::string& host, std::uint16_t port);

private:
#ifdef _WIN32
    using socket_handle_t = std::uintptr_t;
    static constexpr socket_handle_t invalid_socket_ = ~socket_handle_t{0};
#else
    using socket_handle_t = int;
    static constexpr socket_handle_t invalid_socket_ = -1;
#endif
    socket_handle_t fd_{invalid_socket_};
};

}  // namespace mc125::client
