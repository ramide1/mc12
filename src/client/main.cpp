#include "mc125/client/session.h"
#include "mc125/client/tcp_client.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int run_ping(const std::string& host, std::uint16_t port) {
    const auto res = mc125::client::tcp_client::server_list_ping(host, port);
    if (!res) {
        std::cerr << "Ping failed for " << host << ":" << port << '\n';
        return 1;
    }
    std::cout << "MOTD: " << res->motd << '\n'
              << "Players: " << res->online_players << "/" << res->max_players << '\n';
    return 0;
}

int run_connect(const std::string& host, std::uint16_t port, const std::string& username,
                std::size_t max_packets) {
    mc125::client::client_session session;
    session.set_callbacks(mc125::client::session_callbacks{
        [](const std::string& msg) { std::cout << "Chat: " << msg << '\n'; },
        [&session](std::int32_t cx, std::int32_t cz) {
            std::cout << "MapChunk (" << cx << ", " << cz << ") loaded="
                      << session.world().loaded_chunk_count()
                      << " block(0,0,0)=" << session.world().get_block_id(0, 0, 0) << '\n';
        },
        [](const std::string& reason) { std::cout << "Server disconnect: " << reason << '\n'; },
    });

    std::string err;
    if (!session.connect_and_login(host, port, username, err)) {
        std::cerr << err << '\n';
        return 1;
    }

    const auto& p = session.player();
    std::cout << "Logged in: entity_id=" << p.entity_id
              << " level_type=" << p.level_type
              << " dimension=" << p.dimension
              << " max_players=" << static_cast<int>(p.max_players) << '\n';

    std::size_t handled = 0;
    while (max_packets == 0U || handled < max_packets) {
        const auto status = session.poll_next_packet(err);
        if (status == mc125::client::poll_status::disconnected) {
            break;
        }
        if (status == mc125::client::poll_status::error) {
            std::cerr << "Protocol error: " << err << '\n';
            return 1;
        }
        if (status == mc125::client::poll_status::unhandled_packet) {
            std::cout << err << '\n';
            break;
        }
        ++handled;
    }

    std::cout << "Session summary: time=" << session.player().world_time
              << " spawn=(" << session.player().spawn_x << ","
              << session.player().spawn_y << ","
              << session.player().spawn_z << ")"
              << " block(0,0,0)=" << session.world().get_block_id(0, 0, 0)
              << " meta=" << static_cast<int>(session.world().get_metadata(0, 0, 0))
              << '\n';
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage:\n"
                  << "  mc125_client ping <host> <port>\n"
                  << "  mc125_client connect <host> <port> <username> [--max-packets N]\n";
        return 2;
    }

    const std::string cmd = argv[1];
    const std::string host = argv[2];
    const auto port = static_cast<std::uint16_t>(std::atoi(argv[3]));

    if (cmd == "ping") {
        return run_ping(host, port);
    }
    if (cmd == "connect" && argc >= 5) {
        std::size_t max_packets = 0;
        if (argc >= 7 && std::string(argv[5]) == "--max-packets") {
            max_packets = static_cast<std::size_t>(std::strtoull(argv[6], nullptr, 10));
        }
        return run_connect(host, port, argv[4], max_packets);
    }

    std::cerr << "Invalid command or missing username\n";
    return 2;
}
