#include "mc125/assets/zip_reader.h"
#include "mc125/client/session.h"
#include "mc125/client/tcp_client.h"
#include "mc125/input/input_state.h"
#include "mc125/platform/glfw_window.h"
#include "mc125/render/chunk_mesher.h"
#include "mc125/render/renderer.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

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

struct play_options {
    std::string assets_path;
    int width{1280};
    int height{720};
    std::size_t max_frames{0};
};

int run_play(const std::string& host, std::uint16_t port, const std::string& username,
             const play_options& opts) {
    mc125::platform::glfw_window window;
    if (!window.create(opts.width, opts.height, "MC 1.2.5 Clean-Room")) {
        std::cerr << "Failed to create GLFW/OpenGL window. "
                  << "Rebuild with -DMC125_ENABLE_GLFW=ON to enable visual mode.\n";
        return 1;
    }

    mc125::render::renderer r;
    if (!r.init(window.gl_major(), window.gl_minor())) {
        std::cerr << "Failed to initialize renderer for OpenGL "
                  << window.gl_major() << "." << window.gl_minor() << '\n';
        return 1;
    }

    std::cout << "OpenGL " << window.gl_major() << "." << window.gl_minor()
              << " -> backend: " << mc125::render::backend_name(r.active_backend()) << '\n';

    if (!opts.assets_path.empty()) {
        const auto archive = mc125::assets::zip_reader::open_file(opts.assets_path);
        if (!archive) {
            std::cerr << "Warning: could not open assets archive: " << opts.assets_path << '\n';
        } else if (r.load_terrain_from_zip(*archive)) {
            std::cout << "Loaded terrain.png: " << r.terrain_width()
                      << "x" << r.terrain_height() << '\n';
        } else {
            std::cerr << "Warning: terrain.png missing or invalid in " << opts.assets_path << '\n';
        }
    }

    using chunk_key = std::pair<std::int32_t, std::int32_t>;
    std::set<chunk_key> dirty_chunks;
    std::map<chunk_key, mc125::render::chunk_mesh> chunk_meshes;

    mc125::client::client_session session;
    session.set_callbacks(mc125::client::session_callbacks{
        [](const std::string& msg) { std::cout << "Chat: " << msg << '\n'; },
        [&dirty_chunks](std::int32_t cx, std::int32_t cz) {
            dirty_chunks.insert(chunk_key{cx, cz});
            dirty_chunks.insert(chunk_key{cx - 1, cz});
            dirty_chunks.insert(chunk_key{cx + 1, cz});
            dirty_chunks.insert(chunk_key{cx, cz - 1});
            dirty_chunks.insert(chunk_key{cx, cz + 1});
        },
        [](const std::string& reason) { std::cout << "Server disconnect: " << reason << '\n'; },
    });

    std::string err;
    if (!session.connect_and_login(host, port, username, err)) {
        std::cerr << err << '\n';
        return 1;
    }

    mc125::input::input_state input{};
    std::vector<mc125::render::chunk_mesh> frame_meshes;
    std::size_t frames = 0;

    while (!window.should_close() && (opts.max_frames == 0U || frames < opts.max_frames)) {
        window.poll_events(input);

        if (!dirty_chunks.empty()) {
            for (const auto& key : dirty_chunks) {
                if (session.world().find_chunk(key.first, key.second) != nullptr) {
                    chunk_meshes[key] = mc125::render::build_chunk_mesh(
                        session.world(), key.first, key.second);
                } else {
                    chunk_meshes.erase(key);
                }
            }
            dirty_chunks.clear();
        }

        frame_meshes.clear();
        frame_meshes.reserve(chunk_meshes.size());
        for (const auto& kv : chunk_meshes) {
            frame_meshes.push_back(kv.second);
        }

        const auto& p = session.player();
        mc125::render::camera cam;
        cam.x = static_cast<float>(p.x);
        cam.y = static_cast<float>(p.y > 0.0 ? p.y : static_cast<double>(p.spawn_y));
        cam.z = static_cast<float>(p.z);
        cam.yaw_deg = p.yaw;
        cam.pitch_deg = p.pitch;

        r.render_frame(opts.width, opts.height, cam, frame_meshes);
        window.swap_buffers();
        ++frames;
    }

    session.disconnect();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage:\n"
                  << "  mc125_client ping <host> <port>\n"
                  << "  mc125_client connect <host> <port> <username> [--max-packets N]\n"
                  << "  mc125_client play <host> <port> <username> [--assets <path>] [--width W] [--height H] [--max-frames N]\n";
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
    if (cmd == "play" && argc >= 5) {
        play_options opts;
        for (int i = 5; i + 1 < argc; i += 2) {
            const std::string flag = argv[i];
            const std::string val = argv[i + 1];
            if (flag == "--assets") {
                opts.assets_path = val;
            } else if (flag == "--width") {
                opts.width = std::atoi(val.c_str());
            } else if (flag == "--height") {
                opts.height = std::atoi(val.c_str());
            } else if (flag == "--max-frames") {
                opts.max_frames = static_cast<std::size_t>(std::strtoull(val.c_str(), nullptr, 10));
            }
        }
        return run_play(host, port, argv[4], opts);
    }

    std::cerr << "Invalid command or missing username\n";
    return 2;
}
