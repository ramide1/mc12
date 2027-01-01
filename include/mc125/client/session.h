#pragma once

#include "mc125/client/tcp_client.h"
#include "mc125/world/chunk.h"
#include "mc125/world/entity_tracker.h"
#include "mc125/world/inventory.h"
#include "mc125/world/weather.h"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mc125::client {

struct player_state {
    std::int32_t entity_id{0};
    std::int32_t dimension{0};
    std::int32_t game_mode{0};
    std::uint8_t difficulty{0};
    std::uint8_t world_height{128};
    std::uint8_t max_players{0};
    std::string level_type;

    std::int64_t world_time{0};
    std::int32_t spawn_x{0};
    std::int32_t spawn_y{64};
    std::int32_t spawn_z{0};

    double x{0.0};
    double y{0.0};
    double stance{0.0};
    double z{0.0};
    float yaw{0.0F};
    float pitch{0.0F};
    bool on_ground{false};

    std::int16_t health{20};
    std::int16_t food{20};
    float food_saturation{5.0F};
    bool invulnerable{false};
    bool flying{false};
    bool allow_flying{false};
    bool instant_destroy{false};

    float experience_bar{0.0F};
    std::int16_t experience_level{0};
    std::int16_t experience_total{0};
};

struct session_callbacks {
    std::function<void(const std::string&)> on_chat;
    std::function<void(std::int32_t, std::int32_t)> on_chunk_loaded;
    std::function<void(const std::string&)> on_disconnect;
};

enum class poll_status {
    ok,
    disconnected,
    unhandled_packet,
    error
};

// Persistent headless vanilla MC 1.2.5 (protocol 29) client session.
class client_session {
public:
    client_session() = default;

    [[nodiscard]] bool connect_and_login(const std::string& host,
                                         std::uint16_t port,
                                         const std::string& username,
                                         std::string& error_out);

    [[nodiscard]] bool has_pending_data(int timeout_ms = 0) const noexcept { return tcp_.has_readable_data(timeout_ms); }
    [[nodiscard]] poll_status poll_next_packet(std::string& error_out);
    [[nodiscard]] bool send_chat(const std::string& message);
    [[nodiscard]] bool send_position_look();
    [[nodiscard]] bool send_digging(const protocol::pkt_player_digging& pkt);
    [[nodiscard]] bool send_block_placement(const protocol::pkt_player_block_placement& pkt);
    [[nodiscard]] bool send_held_item_change(const protocol::pkt_held_item_change& pkt);
    [[nodiscard]] bool send_window_click(const protocol::pkt_window_click& pkt);
    [[nodiscard]] bool send_use_entity(const protocol::pkt_use_entity& pkt);
    [[nodiscard]] bool send_entity_action(const protocol::pkt_entity_action& pkt);
    [[nodiscard]] bool send_enchant_item(const protocol::pkt_enchant_item& pkt);
    [[nodiscard]] bool send_disconnect(const std::string& reason);
    void disconnect() noexcept { tcp_.close_socket(); }

    void set_callbacks(session_callbacks cb) { callbacks_ = std::move(cb); }

    [[nodiscard]] const player_state& player() const noexcept { return player_; }
    [[nodiscard]] const world::world_cache& world() const noexcept { return world_; }
    [[nodiscard]] world::world_cache& world_mut() noexcept { return world_; }
    [[nodiscard]] const world::hotbar& hotbar() const noexcept { return hotbar_; }
    [[nodiscard]] world::hotbar& hotbar_mut() noexcept { return hotbar_; }
    [[nodiscard]] const world::entity_tracker& entities() const noexcept { return entities_; }
    [[nodiscard]] const world::weather_state& weather() const noexcept { return weather_; }
    [[nodiscard]] const std::unordered_map<std::string, std::int16_t>& player_list() const noexcept { return player_list_; }
    [[nodiscard]] const std::unordered_map<std::int32_t, std::int64_t>& statistics() const noexcept { return statistics_; }
    [[nodiscard]] const std::unordered_map<std::int32_t, std::vector<std::uint8_t>>& item_data() const noexcept { return item_data_; }
    [[nodiscard]] bool is_connected() const noexcept { return tcp_.is_connected(); }

private:
    tcp_client tcp_;
    world::world_cache world_;
    player_state player_;
    world::hotbar hotbar_;
    world::entity_tracker entities_;
    world::weather_state weather_;
    std::unordered_map<std::string, std::int16_t> player_list_;
    std::unordered_map<std::int32_t, std::int64_t> statistics_;
    std::unordered_map<std::int32_t, std::vector<std::uint8_t>> item_data_;
    session_callbacks callbacks_;
};

}  // namespace mc125::client
