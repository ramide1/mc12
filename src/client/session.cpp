#include "mc125/client/session.h"

#include "mc125/core/binary_io.h"
#include "mc125/nbt/compression.h"
#include "mc125/protocol/protocol_29.h"

#include <cmath>
#include <iostream>
#include <vector>

namespace mc125::client {

namespace {

bool recv_fixed_body(const tcp_client& tcp, std::size_t size, std::vector<std::uint8_t>& out) {
    out.resize(size);
    return size == 0U || tcp.recv_exact(out.data(), size);
}

bool recv_skip_metadata(const tcp_client& tcp) {
    for (std::size_t guard = 0; guard < 128U; ++guard) {
        const auto header = tcp.recv_u8();
        if (!header) return false;
        if (*header == 0x7FU) return true;
        const std::uint8_t type = static_cast<std::uint8_t>((*header >> 5U) & 0x07U);
        switch (type) {
            case 0: if (!tcp.recv_u8()) return false; break;
            case 1: if (!tcp.recv_i16_be()) return false; break;
            case 2: if (!tcp.recv_i32_be()) return false; break;
            case 3: if (!tcp.recv_i32_be()) return false; break;
            case 4: if (!tcp.recv_java_utf16be(64)) return false; break;
            case 5:
                if (!tcp.recv_i16_be() || !tcp.recv_u8() || !tcp.recv_i16_be()) return false;
                break;
            case 6:
                if (!tcp.recv_i32_be() || !tcp.recv_i32_be() || !tcp.recv_i32_be()) return false;
                break;
            default: return false;
        }
    }
    return false;
}

}  // namespace

bool client_session::connect_and_login(const std::string& host,
                                       std::uint16_t port,
                                       const std::string& username,
                                       std::string& error_out) {
    if (!tcp_.connect_to(host, port)) {
        error_out = "Failed to connect to " + host + ":" + std::to_string(port);
        return false;
    }

    const std::string hs_str = username + ";" + host + ":" + std::to_string(port);
    const auto hs_pkt = protocol::encode_handshake_c2s(protocol::pkt_handshake_c2s{hs_str});
    if (!hs_pkt || !tcp_.send_all(*hs_pkt)) {
        error_out = "Failed to send handshake";
        return false;
    }

    const auto hs_id = tcp_.recv_u8();
    if (!hs_id || *hs_id != static_cast<std::uint8_t>(protocol::packet_id::handshake)) {
        error_out = "Unexpected handshake response id";
        return false;
    }
    const auto hash = tcp_.recv_java_utf16be(64);
    if (!hash) {
        error_out = "Failed to read handshake hash";
        return false;
    }
    if (*hash != "-") {
        error_out = "Server requires online-mode authentication (hash=" + *hash + ")";
        return false;
    }

    const auto login_req = protocol::encode_login_request(protocol::pkt_login_request{
        protocol::protocol_version_125, username, "", 0, 0, 0, 0, 0});
    if (!login_req || !tcp_.send_all(*login_req)) {
        error_out = "Failed to send login request";
        return false;
    }

    const auto login_id = tcp_.recv_u8();
    if (!login_id) {
        error_out = "Connection closed waiting for login response";
        return false;
    }
    if (*login_id == static_cast<std::uint8_t>(protocol::packet_id::disconnect)) {
        const auto reason = tcp_.recv_java_utf16be(256).value_or("(unknown)");
        error_out = "Disconnected during login: " + reason;
        tcp_.close_socket();
        return false;
    }
    if (*login_id != static_cast<std::uint8_t>(protocol::packet_id::login)) {
        error_out = "Unexpected login response id";
        return false;
    }

    const auto entity_id = tcp_.recv_i32_be();
    const auto unused_user = tcp_.recv_java_utf16be(16);
    const auto level_type = tcp_.recv_java_utf16be(16);
    const auto game_mode = tcp_.recv_i32_be();
    const auto dimension = tcp_.recv_i32_be();
    const auto difficulty = tcp_.recv_u8();
    const auto world_height = tcp_.recv_u8();
    const auto max_players = tcp_.recv_u8();
    if (!entity_id || !unused_user || !level_type || !game_mode || !dimension ||
        !difficulty || !world_height || !max_players) {
        error_out = "Malformed login response";
        return false;
    }

    player_.entity_id = *entity_id;
    player_.level_type = *level_type;
    player_.game_mode = *game_mode;
    player_.dimension = *dimension;
    player_.difficulty = *difficulty;
    player_.world_height = *world_height;
    player_.max_players = *max_players;
    return true;
}

poll_status client_session::poll_next_packet(std::string& error_out) {
    const auto id = tcp_.recv_u8();
    if (!id) {
        tcp_.close_socket();
        return poll_status::disconnected;
    }

    std::vector<std::uint8_t> body;
    switch (static_cast<protocol::packet_id>(*id)) {
        case protocol::packet_id::keep_alive: {
            const auto ka = tcp_.recv_i32_be();
            if (!ka) {
                error_out = "Truncated keep-alive";
                return poll_status::error;
            }
            const auto reply = protocol::encode_keep_alive(protocol::pkt_keep_alive{*ka});
            if (!reply || !tcp_.send_all(*reply)) {
                error_out = "Failed to send keep-alive reply";
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::chat: {
            const auto msg = tcp_.recv_java_utf16be(119);
            if (!msg) {
                error_out = "Truncated chat packet";
                return poll_status::error;
            }
            if (callbacks_.on_chat) {
                callbacks_.on_chat(*msg);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::time_update: {
            const auto t = tcp_.recv_i64_be();
            if (!t) {
                error_out = "Truncated time update";
                return poll_status::error;
            }
            player_.world_time = *t;
            return poll_status::ok;
        }
        case protocol::packet_id::spawn_position: {
            const auto x = tcp_.recv_i32_be();
            const auto y = tcp_.recv_i32_be();
            const auto z = tcp_.recv_i32_be();
            if (!x || !y || !z) {
                error_out = "Truncated spawn position";
                return poll_status::error;
            }
            player_.spawn_x = *x;
            player_.spawn_y = *y;
            player_.spawn_z = *z;
            return poll_status::ok;
        }
        case protocol::packet_id::respawn: {
            const auto dim = tcp_.recv_i32_be();
            const auto diff = tcp_.recv_u8();
            const auto mode = tcp_.recv_u8();
            const auto height = tcp_.recv_i16_be();
            const auto level_type = tcp_.recv_java_utf16be(16);
            if (!dim || !diff || !mode || !height || !level_type) {
                error_out = "Truncated respawn packet";
                return poll_status::error;
            }
            player_.dimension = *dim;
            player_.difficulty = *diff;
            player_.game_mode = *mode;
            player_.world_height = static_cast<std::uint8_t>(*height);
            player_.level_type = *level_type;
            return poll_status::ok;
        }
        case protocol::packet_id::player_position_look: {
            if (!recv_fixed_body(tcp_, 41U, body)) {
                error_out = "Truncated player_position_look";
                return poll_status::error;
            }
            const auto pkt = protocol::decode_player_position_look(body);
            if (!pkt) {
                error_out = "Invalid player_position_look";
                return poll_status::error;
            }
            player_.x = pkt->x;
            player_.stance = pkt->stance;
            player_.y = pkt->y;
            player_.z = pkt->z;
            player_.yaw = pkt->yaw;
            player_.pitch = pkt->pitch;
            player_.on_ground = pkt->on_ground;
            // Echo back to server as vanilla MC 1.2.5 expects
            if (!send_position_look()) {
                error_out = "Failed to echo player_position_look";
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::pre_chunk: {
            const auto x = tcp_.recv_i32_be();
            const auto z = tcp_.recv_i32_be();
            const auto mode = tcp_.recv_u8();
            if (!x || !z || !mode) {
                error_out = "Truncated pre_chunk";
                return poll_status::error;
            }
            world_.apply_pre_chunk(protocol::pkt_pre_chunk{*x, *z, *mode != 0U});
            return poll_status::ok;
        }
        case protocol::packet_id::map_chunk: {
            const auto x = tcp_.recv_i32_be();
            const auto z = tcp_.recv_i32_be();
            const auto ground_up = tcp_.recv_u8();
            const auto primary = tcp_.recv_i16_be();
            const auto add = tcp_.recv_i16_be();
            const auto comp_size = tcp_.recv_i32_be();
            const auto unused = tcp_.recv_i32_be();
            if (!x || !z || !ground_up || !primary || !add || !comp_size || !unused || *comp_size < 0) {
                error_out = "Malformed map_chunk header";
                return poll_status::error;
            }
            std::vector<std::uint8_t> comp;
            if (!recv_fixed_body(tcp_, static_cast<std::size_t>(*comp_size), comp)) {
                error_out = "Truncated map_chunk payload";
                return poll_status::error;
            }
            const auto raw = nbt::decompress_bytes(comp, nbt::compression_format::zlib);
            if (!raw) {
                error_out = "Failed to inflate map_chunk payload";
                return poll_status::error;
            }
            protocol::pkt_map_chunk pkt{
                *x, *z, *ground_up != 0U,
                static_cast<std::uint16_t>(*primary),
                static_cast<std::uint16_t>(*add),
                comp};
            if (!world_.apply_map_chunk(pkt, *raw)) {
                error_out = "Failed to unpack map_chunk payload";
                return poll_status::error;
            }
            if (callbacks_.on_chunk_loaded) {
                callbacks_.on_chunk_loaded(*x, *z);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::multi_block_change: {
            const auto cx = tcp_.recv_i32_be();
            const auto cz = tcp_.recv_i32_be();
            const auto count = tcp_.recv_i16_be();
            const auto data_size = tcp_.recv_i32_be();
            if (!cx || !cz || !count || !data_size || *count < 0 || *data_size < 0) {
                error_out = "Malformed multi_block_change header";
                return poll_status::error;
            }
            std::vector<std::uint8_t> payload;
            if (!recv_fixed_body(tcp_, static_cast<std::size_t>(*data_size), payload)) {
                error_out = "Truncated multi_block_change payload";
                return poll_status::error;
            }
            core::binary_writer w(14U + payload.size());
            w.write_i32_be(*cx);
            w.write_i32_be(*cz);
            w.write_i16_be(*count);
            w.write_i32_be(*data_size);
            w.write_bytes(payload);
            const auto pkt = protocol::decode_multi_block_change(w.data());
            if (!pkt) {
                error_out = "Invalid multi_block_change records";
                return poll_status::error;
            }
            world_.apply_multi_block_change(*pkt);
            return poll_status::ok;
        }
        case protocol::packet_id::block_change: {
            const auto x = tcp_.recv_i32_be();
            const auto y = tcp_.recv_u8();
            const auto z = tcp_.recv_i32_be();
            const auto type = tcp_.recv_u8();
            const auto meta = tcp_.recv_u8();
            if (!x || !y || !z || !type || !meta) {
                error_out = "Truncated block_change";
                return poll_status::error;
            }
            world_.apply_block_change(protocol::pkt_block_change{
                *x, static_cast<std::int8_t>(*y), *z,
                static_cast<std::int8_t>(*type), static_cast<std::int8_t>(*meta)});
            return poll_status::ok;
        }
        case protocol::packet_id::update_health: {
            if (!recv_fixed_body(tcp_, 8U, body)) {
                error_out = "Truncated update_health";
                return poll_status::error;
            }
            const auto pkt = protocol::decode_update_health(body);
            if (!pkt) {
                error_out = "Invalid update_health";
                return poll_status::error;
            }
            player_.health = pkt->health;
            player_.food = pkt->food;
            player_.food_saturation = pkt->food_saturation;
            return poll_status::ok;
        }
        case protocol::packet_id::named_entity_spawn: {
            const auto eid = tcp_.recv_i32_be();
            const auto name = tcp_.recv_java_utf16be(16);
            const auto x = tcp_.recv_i32_be();
            const auto y = tcp_.recv_i32_be();
            const auto z = tcp_.recv_i32_be();
            const auto yaw = tcp_.recv_u8();
            const auto pitch = tcp_.recv_u8();
            const auto item = tcp_.recv_i16_be();
            if (!eid || !name || !x || !y || !z || !yaw || !pitch || !item) {
                error_out = "Truncated named_entity_spawn";
                return poll_status::error;
            }
            world::tracked_entity ent;
            ent.entity_id = *eid;
            ent.kind = world::entity_kind::player;
            ent.name = *name;
            ent.raw_x = *x;
            ent.raw_y = *y;
            ent.raw_z = *z;
            ent.yaw = static_cast<std::int8_t>(*yaw);
            ent.pitch = static_cast<std::int8_t>(*pitch);
            ent.item_id = *item;
            entities_.upsert(std::move(ent));
            return poll_status::ok;
        }
        case protocol::packet_id::pickup_spawn: {
            if (!recv_fixed_body(tcp_, 24U, body)) {
                error_out = "Truncated pickup_spawn";
                return poll_status::error;
            }
            if (const auto pkt = protocol::decode_pickup_spawn(body)) {
                world::tracked_entity ent;
                ent.entity_id = pkt->entity_id;
                ent.kind = world::entity_kind::pickup;
                ent.item_id = pkt->item_id;
                ent.item_count = pkt->count;
                ent.item_damage = pkt->damage;
                ent.raw_x = pkt->x;
                ent.raw_y = pkt->y;
                ent.raw_z = pkt->z;
                ent.yaw = pkt->yaw;
                ent.pitch = pkt->pitch;
                entities_.upsert(std::move(ent));
            }
            return poll_status::ok;
        }
        case protocol::packet_id::mob_spawn: {
            const auto eid = tcp_.recv_i32_be();
            const auto mtype = tcp_.recv_u8();
            const auto x = tcp_.recv_i32_be();
            const auto y = tcp_.recv_i32_be();
            const auto z = tcp_.recv_i32_be();
            const auto yaw = tcp_.recv_u8();
            const auto pitch = tcp_.recv_u8();
            const auto head_yaw = tcp_.recv_u8();
            if (!eid || !mtype || !x || !y || !z || !yaw || !pitch || !head_yaw ||
                !recv_skip_metadata(tcp_)) {
                error_out = "Truncated mob_spawn";
                return poll_status::error;
            }
            world::tracked_entity ent;
            ent.entity_id = *eid;
            ent.kind = world::entity_kind::mob;
            ent.mob_type = static_cast<std::int8_t>(*mtype);
            ent.raw_x = *x;
            ent.raw_y = *y;
            ent.raw_z = *z;
            ent.yaw = static_cast<std::int8_t>(*yaw);
            ent.pitch = static_cast<std::int8_t>(*pitch);
            entities_.upsert(std::move(ent));
            return poll_status::ok;
        }
        case protocol::packet_id::entity_metadata: {
            if (!tcp_.recv_i32_be() || !recv_skip_metadata(tcp_)) {
                error_out = "Truncated entity_metadata";
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::entity_velocity: {
            if (!recv_fixed_body(tcp_, 10U, body)) {
                error_out = "Truncated entity_velocity";
                return poll_status::error;
            }
            if (const auto pkt = protocol::decode_entity_velocity(body)) {
                entities_.apply_velocity(pkt->entity_id, pkt->vx, pkt->vy, pkt->vz);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::entity_relative_move: {
            if (!recv_fixed_body(tcp_, 7U, body)) {
                error_out = "Truncated entity_relative_move";
                return poll_status::error;
            }
            if (const auto pkt = protocol::decode_entity_relative_move(body)) {
                entities_.apply_relative_move(pkt->entity_id, pkt->dx, pkt->dy, pkt->dz);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::entity_look: {
            if (!recv_fixed_body(tcp_, 6U, body)) {
                error_out = "Truncated entity_look";
                return poll_status::error;
            }
            if (const auto pkt = protocol::decode_entity_look(body)) {
                entities_.apply_look(pkt->entity_id, pkt->yaw, pkt->pitch);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::entity_look_move: {
            if (!recv_fixed_body(tcp_, 9U, body)) {
                error_out = "Truncated entity_look_move";
                return poll_status::error;
            }
            if (const auto pkt = protocol::decode_entity_look_move(body)) {
                entities_.apply_relative_move(pkt->entity_id, pkt->dx, pkt->dy, pkt->dz);
                entities_.apply_look(pkt->entity_id, pkt->yaw, pkt->pitch);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::entity_teleport: {
            if (!recv_fixed_body(tcp_, 18U, body)) {
                error_out = "Truncated entity_teleport";
                return poll_status::error;
            }
            if (const auto pkt = protocol::decode_entity_teleport(body)) {
                entities_.apply_teleport(pkt->entity_id, pkt->x, pkt->y, pkt->z, pkt->yaw, pkt->pitch);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::open_window: {
            const auto wid = tcp_.recv_u8();
            const auto inv_type = tcp_.recv_u8();
            const auto title = tcp_.recv_java_utf16be(32);
            const auto slots = tcp_.recv_u8();
            if (!wid || !inv_type || !title || !slots) {
                error_out = "Truncated open_window";
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::update_progress_bar: {
            if (!recv_fixed_body(tcp_, 5U, body)) {
                error_out = "Truncated update_progress_bar";
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::destroy_entity: {
            const auto eid = tcp_.recv_i32_be();
            if (!eid) {
                error_out = "Truncated destroy_entity";
                return poll_status::error;
            }
            entities_.remove(*eid);
            return poll_status::ok;
        }
        case protocol::packet_id::new_invalid_state: {
            if (!recv_fixed_body(tcp_, 2U, body)) {
                error_out = "Truncated new_invalid_state";
                return poll_status::error;
            }
            const auto pkt = protocol::decode_new_invalid_state(body);
            if (!pkt) return poll_status::error;
            if (pkt->reason == 3) {
                player_.game_mode = pkt->game_mode;
            } else {
                weather_.apply_state_packet(pkt->reason);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::close_window: {
            if (!tcp_.recv_u8()) {
                error_out = "Truncated close_window";
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::player_abilities: {
            if (!recv_fixed_body(tcp_, 4U, body)) {
                error_out = "Truncated player_abilities";
                return poll_status::error;
            }
            const auto pkt = protocol::decode_player_abilities(body);
            if (!pkt) return poll_status::error;
            player_.invulnerable = pkt->invulnerable;
            player_.flying = pkt->flying;
            player_.allow_flying = pkt->allow_flying;
            player_.instant_destroy = pkt->instant_destroy;
            return poll_status::ok;
        }
        case protocol::packet_id::set_slot: {
            const auto wid = tcp_.recv_u8();
            const auto slot = tcp_.recv_i16_be();
            const auto item_id = tcp_.recv_i16_be();
            if (!wid || !slot || !item_id) {
                error_out = "Truncated set_slot";
                return poll_status::error;
            }
            std::uint8_t cnt = 0U;
            std::int16_t dmg = 0;
            if (*item_id >= 0) {
                const auto raw_cnt = tcp_.recv_u8();
                const auto raw_dmg = tcp_.recv_i16_be();
                if (!raw_cnt || !raw_dmg) {
                    error_out = "Truncated set_slot item";
                    return poll_status::error;
                }
                cnt = *raw_cnt;
                dmg = *raw_dmg;
                if (protocol::is_nbt_slot_item_125(*item_id)) {
                    const auto nbt_len = tcp_.recv_i16_be();
                    if (!nbt_len) {
                        error_out = "Truncated set_slot nbt len";
                        return poll_status::error;
                    }
                    if (*nbt_len > 0 && !recv_fixed_body(tcp_, static_cast<std::size_t>(*nbt_len), body)) {
                        error_out = "Truncated set_slot nbt blob";
                        return poll_status::error;
                    }
                }
            }
            if (static_cast<std::int8_t>(*wid) == 0 && *slot >= 36 && *slot <= 44) {
                hotbar_.set_slot(static_cast<std::size_t>(*slot - 36),
                                 world::item_stack{*item_id, cnt, dmg});
            }
            return poll_status::ok;
        }
        case protocol::packet_id::set_window_items: {
            const auto wid = tcp_.recv_u8();
            const auto count = tcp_.recv_i16_be();
            if (!wid || !count || *count < 0) {
                error_out = "Malformed set_window_items header";
                return poll_status::error;
            }
            const bool is_player_inv = (static_cast<std::int8_t>(*wid) == 0);
            for (std::int16_t i = 0; i < *count; ++i) {
                const auto item_id = tcp_.recv_i16_be();
                if (!item_id) {
                    error_out = "Truncated set_window_items slot";
                    return poll_status::error;
                }
                std::uint8_t cnt = 0U;
                std::int16_t dmg = 0;
                if (*item_id >= 0) {
                    const auto raw_cnt = tcp_.recv_u8();
                    const auto raw_dmg = tcp_.recv_i16_be();
                    if (!raw_cnt || !raw_dmg) {
                        error_out = "Truncated set_window_items item";
                        return poll_status::error;
                    }
                    cnt = *raw_cnt;
                    dmg = *raw_dmg;
                    if (protocol::is_nbt_slot_item_125(*item_id)) {
                        const auto nbt_len = tcp_.recv_i16_be();
                        if (!nbt_len) {
                            error_out = "Truncated set_window_items nbt len";
                            return poll_status::error;
                        }
                        if (*nbt_len > 0 && !recv_fixed_body(tcp_, static_cast<std::size_t>(*nbt_len), body)) {
                            error_out = "Truncated set_window_items nbt blob";
                            return poll_status::error;
                        }
                    }
                }
                if (is_player_inv && i >= 36 && i <= 44) {
                    hotbar_.set_slot(static_cast<std::size_t>(i - 36),
                                     world::item_stack{*item_id, cnt, dmg});
                }
            }
            return poll_status::ok;
        }
        case protocol::packet_id::update_sign: {
            const auto x = tcp_.recv_i32_be();
            const auto y = tcp_.recv_i16_be();
            const auto z = tcp_.recv_i32_be();
            if (!x || !y || !z) return poll_status::error;
            for (int i = 0; i < 4; ++i) {
                if (!tcp_.recv_java_utf16be(15)) return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::entity_equipment: {
            if (!recv_fixed_body(tcp_, 10U, body)) return poll_status::error;
            if (!protocol::decode_entity_equipment(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::use_bed: {
            if (!recv_fixed_body(tcp_, 14U, body)) return poll_status::error;
            if (!protocol::decode_use_bed(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::animation: {
            if (!recv_fixed_body(tcp_, 5U, body)) return poll_status::error;
            if (!protocol::decode_animation(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::collect_item: {
            if (!recv_fixed_body(tcp_, 8U, body)) return poll_status::error;
            const auto pkt = protocol::decode_collect_item(body);
            if (!pkt) return poll_status::error;
            entities_.remove(pkt->collected_id);
            return poll_status::ok;
        }
        case protocol::packet_id::spawn_object: {
            std::vector<std::uint8_t> head;
            if (!recv_fixed_body(tcp_, 17U, head)) return poll_status::error;
            const auto thrower_id = tcp_.recv_i32_be();
            if (!thrower_id) return poll_status::error;
            body = head;
            body.push_back(static_cast<std::uint8_t>((*thrower_id >> 24) & 0xFF));
            body.push_back(static_cast<std::uint8_t>((*thrower_id >> 16) & 0xFF));
            body.push_back(static_cast<std::uint8_t>((*thrower_id >> 8) & 0xFF));
            body.push_back(static_cast<std::uint8_t>(*thrower_id & 0xFF));
            if (*thrower_id > 0) {
                std::vector<std::uint8_t> vel;
                if (!recv_fixed_body(tcp_, 6U, vel)) return poll_status::error;
                body.insert(body.end(), vel.begin(), vel.end());
            }
            const auto pkt = protocol::decode_spawn_object(body);
            if (!pkt) return poll_status::error;
            world::tracked_entity ent;
            ent.entity_id = pkt->entity_id;
            ent.kind = world::entity_kind::object;
            ent.mob_type = pkt->type;
            ent.raw_x = pkt->x;
            ent.raw_y = pkt->y;
            ent.raw_z = pkt->z;
            ent.vx = pkt->vx;
            ent.vy = pkt->vy;
            ent.vz = pkt->vz;
            entities_.upsert(std::move(ent));
            return poll_status::ok;
        }
        case protocol::packet_id::spawn_painting: {
            const auto eid = tcp_.recv_i32_be();
            const auto title = tcp_.recv_java_utf16be(32);
            const auto x = tcp_.recv_i32_be();
            const auto y = tcp_.recv_i32_be();
            const auto z = tcp_.recv_i32_be();
            const auto dir = tcp_.recv_i32_be();
            if (!eid || !title || !x || !y || !z || !dir) return poll_status::error;
            world::tracked_entity ent;
            ent.entity_id = *eid;
            ent.kind = world::entity_kind::painting;
            ent.name = *title;
            ent.raw_x = *x * 32;
            ent.raw_y = *y * 32;
            ent.raw_z = *z * 32;
            entities_.upsert(std::move(ent));
            return poll_status::ok;
        }
        case protocol::packet_id::spawn_exp_orb: {
            if (!recv_fixed_body(tcp_, 18U, body)) return poll_status::error;
            const auto pkt = protocol::decode_spawn_exp_orb(body);
            if (!pkt) return poll_status::error;
            world::tracked_entity ent;
            ent.entity_id = pkt->entity_id;
            ent.kind = world::entity_kind::exp_orb;
            ent.raw_x = pkt->x;
            ent.raw_y = pkt->y;
            ent.raw_z = pkt->z;
            ent.item_damage = pkt->count;
            entities_.upsert(std::move(ent));
            return poll_status::ok;
        }
        case protocol::packet_id::entity: {
            if (!recv_fixed_body(tcp_, 4U, body)) return poll_status::error;
            if (!protocol::decode_entity(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::entity_head_look: {
            if (!recv_fixed_body(tcp_, 5U, body)) return poll_status::error;
            const auto pkt = protocol::decode_entity_head_look(body);
            if (!pkt) return poll_status::error;
            entities_.apply_head_look(pkt->entity_id, pkt->head_yaw);
            return poll_status::ok;
        }
        case protocol::packet_id::entity_status: {
            if (!recv_fixed_body(tcp_, 5U, body)) return poll_status::error;
            if (!protocol::decode_entity_status(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::attach_entity: {
            if (!recv_fixed_body(tcp_, 8U, body)) return poll_status::error;
            const auto pkt = protocol::decode_attach_entity(body);
            if (!pkt) return poll_status::error;
            entities_.apply_attach(pkt->entity_id, pkt->vehicle_id);
            return poll_status::ok;
        }
        case protocol::packet_id::entity_effect: {
            if (!recv_fixed_body(tcp_, 8U, body)) return poll_status::error;
            if (!protocol::decode_entity_effect(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::remove_entity_effect: {
            if (!recv_fixed_body(tcp_, 5U, body)) return poll_status::error;
            if (!protocol::decode_remove_entity_effect(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::set_experience: {
            if (!recv_fixed_body(tcp_, 8U, body)) return poll_status::error;
            const auto pkt = protocol::decode_set_experience(body);
            if (!pkt) return poll_status::error;
            player_.experience_bar = pkt->bar;
            player_.experience_level = pkt->level;
            player_.experience_total = pkt->total;
            return poll_status::ok;
        }
        case protocol::packet_id::block_action: {
            if (!recv_fixed_body(tcp_, 12U, body)) return poll_status::error;
            if (!protocol::decode_block_action(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::explosion: {
            std::vector<std::uint8_t> head;
            if (!recv_fixed_body(tcp_, 28U, head)) return poll_status::error;
            const auto count = tcp_.recv_i32_be();
            if (!count || *count < 0) return poll_status::error;
            body = head;
            body.push_back(static_cast<std::uint8_t>((*count >> 24) & 0xFF));
            body.push_back(static_cast<std::uint8_t>((*count >> 16) & 0xFF));
            body.push_back(static_cast<std::uint8_t>((*count >> 8) & 0xFF));
            body.push_back(static_cast<std::uint8_t>(*count & 0xFF));
            if (*count > 0) {
                std::vector<std::uint8_t> recs;
                if (!recv_fixed_body(tcp_, static_cast<std::size_t>(*count) * 3U, recs)) {
                    return poll_status::error;
                }
                body.insert(body.end(), recs.begin(), recs.end());
            }
            const auto pkt = protocol::decode_explosion(body);
            if (!pkt) return poll_status::error;
            const auto bx = static_cast<std::int32_t>(std::floor(pkt->x));
            const auto by = static_cast<std::int32_t>(std::floor(pkt->y));
            const auto bz = static_cast<std::int32_t>(std::floor(pkt->z));
            for (const auto& off : pkt->records) {
                world_.set_block(bx + off.dx, by + off.dy, bz + off.dz, 0, 0);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::sound_effect: {
            if (!recv_fixed_body(tcp_, 17U, body)) return poll_status::error;
            if (!protocol::decode_sound_effect(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::thunderbolt: {
            if (!recv_fixed_body(tcp_, 17U, body)) return poll_status::error;
            if (!protocol::decode_thunderbolt(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::confirm_transaction: {
            if (!recv_fixed_body(tcp_, 4U, body)) return poll_status::error;
            if (!protocol::decode_confirm_transaction(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::creative_inventory_action: {
            const auto slot = tcp_.recv_i16_be();
            const auto item_id = tcp_.recv_i16_be();
            if (!slot || !item_id) return poll_status::error;
            if (*item_id >= 0) {
                if (!recv_fixed_body(tcp_, 3U, body)) return poll_status::error;
                if (protocol::is_nbt_slot_item_125(*item_id)) {
                    const auto nbt_len = tcp_.recv_i16_be();
                    if (!nbt_len) return poll_status::error;
                    if (*nbt_len > 0 && !recv_fixed_body(tcp_, static_cast<std::size_t>(*nbt_len), body)) {
                        return poll_status::error;
                    }
                }
            }
            return poll_status::ok;
        }
        case protocol::packet_id::item_data: {
            std::vector<std::uint8_t> head;
            if (!recv_fixed_body(tcp_, 4U, head)) return poll_status::error;
            const auto len = tcp_.recv_u8();
            if (!len) return poll_status::error;
            body = head;
            body.push_back(*len);
            if (*len > 0U) {
                std::vector<std::uint8_t> payload;
                if (!recv_fixed_body(tcp_, static_cast<std::size_t>(*len), payload)) {
                    return poll_status::error;
                }
                body.insert(body.end(), payload.begin(), payload.end());
            }
            const auto pkt = protocol::decode_item_data(body);
            if (!pkt) return poll_status::error;
            item_data_[pkt->item_id] = pkt->data;
            return poll_status::ok;
        }
        case protocol::packet_id::update_tile_entity: {
            if (!recv_fixed_body(tcp_, 23U, body)) return poll_status::error;
            if (!protocol::decode_update_tile_entity(body)) return poll_status::error;
            return poll_status::ok;
        }
        case protocol::packet_id::increment_statistic: {
            if (!recv_fixed_body(tcp_, 5U, body)) return poll_status::error;
            const auto pkt = protocol::decode_increment_statistic(body);
            if (!pkt) return poll_status::error;
            statistics_[pkt->statistic_id] += static_cast<std::int64_t>(pkt->amount);
            return poll_status::ok;
        }
        case protocol::packet_id::player_list_item: {
            const auto player_name = tcp_.recv_java_utf16be(16);
            const auto online = tcp_.recv_u8();
            const auto ping_ms = tcp_.recv_i16_be();
            if (!player_name || !online || !ping_ms) return poll_status::error;
            if (*online != 0U) {
                player_list_[*player_name] = *ping_ms;
            } else {
                player_list_.erase(*player_name);
            }
            return poll_status::ok;
        }
        case protocol::packet_id::plugin_message: {
            const auto channel = tcp_.recv_java_utf16be(16);
            const auto len = tcp_.recv_i16_be();
            if (!channel || !len || *len < 0) return poll_status::error;
            if (!recv_fixed_body(tcp_, static_cast<std::size_t>(*len), body)) {
                return poll_status::error;
            }
            return poll_status::ok;
        }
        case protocol::packet_id::disconnect: {
            const auto reason = tcp_.recv_java_utf16be(256).value_or("");
            if (callbacks_.on_disconnect) {
                callbacks_.on_disconnect(reason);
            }
            tcp_.close_socket();
            return poll_status::disconnected;
        }
        default:
            error_out = "Unhandled packet id: " + std::to_string(static_cast<int>(*id));
            return poll_status::unhandled_packet;
    }
}

bool client_session::send_chat(const std::string& message) {
    const auto pkt = protocol::encode_chat(protocol::pkt_chat{message});
    return pkt && tcp_.send_all(*pkt);
}

bool client_session::send_position_look() {
    const auto pkt = protocol::encode_player_position_look(protocol::pkt_player_position_look{
        player_.x, player_.stance, player_.y, player_.z,
        player_.yaw, player_.pitch, player_.on_ground});
    return pkt && tcp_.send_all(*pkt);
}

bool client_session::send_digging(const protocol::pkt_player_digging& pkt) {
    const auto frame = protocol::encode_player_digging(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_block_placement(const protocol::pkt_player_block_placement& pkt) {
    const auto frame = protocol::encode_player_block_placement(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_held_item_change(const protocol::pkt_held_item_change& pkt) {
    const auto frame = protocol::encode_held_item_change(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_window_click(const protocol::pkt_window_click& pkt) {
    const auto frame = protocol::encode_window_click(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_use_entity(const protocol::pkt_use_entity& pkt) {
    const auto frame = protocol::encode_use_entity(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_entity_action(const protocol::pkt_entity_action& pkt) {
    const auto frame = protocol::encode_entity_action(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_enchant_item(const protocol::pkt_enchant_item& pkt) {
    const auto frame = protocol::encode_enchant_item(pkt);
    return frame.has_value() && tcp_.send_all(*frame);
}

bool client_session::send_disconnect(const std::string& reason) {
    const auto frame = protocol::encode_disconnect(protocol::pkt_disconnect{reason});
    const bool sent = frame.has_value() && tcp_.send_all(*frame);
    tcp_.shutdown_write();
    return sent;
}

}  // namespace mc125::client
