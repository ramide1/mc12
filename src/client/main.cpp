#include "mc125/client/tcp_client.h"
#include "mc125/nbt/compression.h"
#include "mc125/protocol/protocol_29.h"
#include "mc125/world/chunk.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace mc125;

int run_ping(const std::string& host, std::uint16_t port) {
    const auto res = client::tcp_client::server_list_ping(host, port);
    if (!res) {
        std::cerr << "Ping failed for " << host << ":" << port << '\n';
        return 1;
    }
    std::cout << "MOTD: " << res->motd << '\n'
              << "Players: " << res->online_players << "/" << res->max_players << '\n';
    return 0;
}

int run_connect(const std::string& host, std::uint16_t port, const std::string& username) {
    client::tcp_client tcp;
    if (!tcp.connect_to(host, port)) {
        std::cerr << "Failed to connect to " << host << ":" << port << '\n';
        return 1;
    }

    const std::string hs_str = username + ";" + host + ":" + std::to_string(port);
    const auto hs_pkt = protocol::encode_handshake_c2s(protocol::pkt_handshake_c2s{hs_str});
    if (!hs_pkt || !tcp.send_all(*hs_pkt)) {
        std::cerr << "Failed to send handshake\n";
        return 1;
    }

    const auto hs_id = tcp.recv_u8();
    if (!hs_id || *hs_id != static_cast<std::uint8_t>(protocol::packet_id::handshake)) {
        std::cerr << "Unexpected handshake response id\n";
        return 1;
    }
    const auto hash = tcp.recv_java_utf16be(64);
    if (!hash) {
        std::cerr << "Failed to read handshake hash\n";
        return 1;
    }
    std::cout << "Handshake hash: " << *hash << '\n';
    if (*hash != "-") {
        std::cerr << "Server requires online-mode authentication (not supported in V1)\n";
        return 2;
    }

    const auto login_req = protocol::encode_login_request(protocol::pkt_login_request{
        protocol::protocol_version_125, username, "", 0, 0, 0, 0, 0});
    if (!login_req || !tcp.send_all(*login_req)) {
        std::cerr << "Failed to send login request\n";
        return 1;
    }

    const auto login_id = tcp.recv_u8();
    if (!login_id) {
        std::cerr << "Connection closed waiting for login response\n";
        return 1;
    }
    if (*login_id == static_cast<std::uint8_t>(protocol::packet_id::disconnect)) {
        const auto reason = tcp.recv_java_utf16be(256).value_or("(unknown)");
        std::cerr << "Disconnected: " << reason << '\n';
        return 1;
    }
    if (*login_id != static_cast<std::uint8_t>(protocol::packet_id::login)) {
        std::cerr << "Unexpected login response id: " << static_cast<int>(*login_id) << '\n';
        return 1;
    }

    const auto entity_id = tcp.recv_i32_be();
    const auto unused_user = tcp.recv_java_utf16be(16);
    const auto level_type = tcp.recv_java_utf16be(16);
    const auto game_mode = tcp.recv_i32_be();
    const auto dimension = tcp.recv_i32_be();
    const auto difficulty = tcp.recv_u8();
    const auto world_height = tcp.recv_u8();
    const auto max_players = tcp.recv_u8();
    if (!entity_id || !unused_user || !level_type || !game_mode || !dimension ||
        !difficulty || !world_height || !max_players) {
        std::cerr << "Malformed login response\n";
        return 1;
    }

    std::cout << "Logged in: entity_id=" << *entity_id
              << " level_type=" << *level_type
              << " dimension=" << *dimension
              << " max_players=" << static_cast<int>(*max_players) << '\n';

    world::world_cache world;

    for (int i = 0; i < 32; ++i) {
        const auto id = tcp.recv_u8();
        if (!id) break;

        switch (static_cast<protocol::packet_id>(*id)) {
            case protocol::packet_id::keep_alive: {
                const auto ka = tcp.recv_i32_be();
                if (!ka) return 1;
                std::cout << "KeepAlive id=" << *ka << '\n';
                const auto reply = protocol::encode_keep_alive(protocol::pkt_keep_alive{*ka});
                if (!reply || !tcp.send_all(*reply)) return 1;
                break;
            }
            case protocol::packet_id::chat: {
                const auto msg = tcp.recv_java_utf16be(119);
                if (!msg) return 1;
                std::cout << "Chat: " << *msg << '\n';
                break;
            }
            case protocol::packet_id::pre_chunk: {
                const auto x = tcp.recv_i32_be();
                const auto z = tcp.recv_i32_be();
                const auto mode = tcp.recv_u8();
                if (!x || !z || !mode) return 1;
                world.apply_pre_chunk(protocol::pkt_pre_chunk{*x, *z, *mode != 0U});
                std::cout << "PreChunk (" << *x << ", " << *z << ") mode=" << static_cast<int>(*mode)
                          << " loaded=" << world.loaded_chunk_count() << '\n';
                break;
            }
            case protocol::packet_id::map_chunk: {
                const auto x = tcp.recv_i32_be();
                const auto z = tcp.recv_i32_be();
                const auto ground_up = tcp.recv_u8();
                const auto primary = tcp.recv_i16_be();
                const auto add = tcp.recv_i16_be();
                const auto comp_size = tcp.recv_i32_be();
                const auto unused = tcp.recv_i32_be();
                if (!x || !z || !ground_up || !primary || !add || !comp_size || !unused || *comp_size < 0) {
                    return 1;
                }
                std::vector<std::uint8_t> comp(static_cast<std::size_t>(*comp_size));
                if (!comp.empty() && !tcp.recv_exact(comp.data(), comp.size())) return 1;
                const auto raw = nbt::decompress_bytes(comp, nbt::compression_format::zlib);
                if (!raw) {
                    std::cerr << "Failed to inflate 0x33 chunk payload\n";
                    return 1;
                }
                protocol::pkt_map_chunk pkt{
                    *x,
                    *z,
                    *ground_up != 0U,
                    static_cast<std::uint16_t>(*primary),
                    static_cast<std::uint16_t>(*add),
                    comp};
                if (!world.apply_map_chunk(pkt, *raw)) {
                    std::cerr << "Failed to unpack 0x33 chunk payload\n";
                    return 1;
                }
                std::cout << "MapChunk (" << *x << ", " << *z << ") compressed=" << comp.size()
                          << " inflated=" << raw->size()
                          << " block(0,0,0)=" << world.get_block_id(0, 0, 0) << '\n';
                break;
            }
            case protocol::packet_id::block_change: {
                const auto x = tcp.recv_i32_be();
                const auto y = tcp.recv_u8();
                const auto z = tcp.recv_i32_be();
                const auto type = tcp.recv_u8();
                const auto meta = tcp.recv_u8();
                if (!x || !y || !z || !type || !meta) return 1;
                world.apply_block_change(protocol::pkt_block_change{
                    *x,
                    static_cast<std::int8_t>(*y),
                    *z,
                    static_cast<std::int8_t>(*type),
                    static_cast<std::int8_t>(*meta)});
                std::cout << "BlockChange (" << *x << ", " << static_cast<int>(*y) << ", " << *z
                          << ") id=" << world.get_block_id(*x, static_cast<std::int32_t>(*y), *z)
                          << " meta=" << static_cast<int>(world.get_metadata(*x, static_cast<std::int32_t>(*y), *z))
                          << '\n';
                break;
            }
            case protocol::packet_id::disconnect: {
                const auto reason = tcp.recv_java_utf16be(256).value_or("");
                std::cout << "Server disconnect: " << reason << '\n';
                return 0;
            }
            default:
                std::cout << "Unhandled packet 0x" << std::hex << static_cast<int>(*id) << std::dec << '\n';
                return 0;
        }
    }

    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage:\n"
                  << "  mc125_client ping <host> <port>\n"
                  << "  mc125_client connect <host> <port> <username>\n";
        return 2;
    }

    const std::string cmd = argv[1];
    const std::string host = argv[2];
    const auto port = static_cast<std::uint16_t>(std::atoi(argv[3]));

    if (cmd == "ping") {
        return run_ping(host, port);
    }
    if (cmd == "connect" && argc >= 5) {
        return run_connect(host, port, argv[4]);
    }

    std::cerr << "Invalid command or missing username\n";
    return 2;
}
