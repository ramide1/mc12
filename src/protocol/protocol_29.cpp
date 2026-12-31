#include "mc125/protocol/protocol_29.h"

#include "mc125/core/binary_io.h"

namespace mc125::protocol {

namespace {

using mc125::core::binary_reader;
using mc125::core::binary_writer;

}  // namespace

std::optional<std::vector<std::uint8_t>> encode_keep_alive(const pkt_keep_alive& p) {
    binary_writer w(5);
    w.write_u8(static_cast<std::uint8_t>(packet_id::keep_alive));
    w.write_i32_be(p.keep_alive_id);
    return w.take_data();
}

std::optional<pkt_keep_alive> decode_keep_alive(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto id = r.read_i32_be();
    if (!id) return std::nullopt;
    return pkt_keep_alive{*id};
}

std::optional<std::vector<std::uint8_t>> encode_login_request(const pkt_login_request& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::login));
    w.write_i32_be(p.protocol_version);
    if (!w.write_java_utf16be(p.username, 16)) return std::nullopt;
    if (!w.write_java_utf16be(p.level_type, 16)) return std::nullopt;
    w.write_i32_be(p.server_mode);
    w.write_i32_be(p.dimension);
    w.write_i8(p.difficulty);
    w.write_u8(p.world_height);
    w.write_u8(p.max_players);
    return w.take_data();
}

std::optional<pkt_login_request> decode_login_response(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    pkt_login_request out;
    const auto entity_id = r.read_i32_be();
    const auto unused_name = r.read_java_utf16be(16);
    const auto level_type = r.read_java_utf16be(16);
    const auto server_mode = r.read_i32_be();
    const auto dimension = r.read_i32_be();
    const auto difficulty = r.read_i8();
    const auto world_height = r.read_u8();
    const auto max_players = r.read_u8();
    if (!entity_id || !unused_name || !level_type || !server_mode || !dimension ||
        !difficulty || !world_height || !max_players) {
        return std::nullopt;
    }
    out.protocol_version = *entity_id;
    out.username = *unused_name;
    out.level_type = *level_type;
    out.server_mode = *server_mode;
    out.dimension = *dimension;
    out.difficulty = *difficulty;
    out.world_height = *world_height;
    out.max_players = *max_players;
    return out;
}

std::optional<std::vector<std::uint8_t>> encode_handshake_c2s(const pkt_handshake_c2s& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::handshake));
    if (!w.write_java_utf16be(p.username_and_host, 64)) return std::nullopt;
    return w.take_data();
}

std::optional<pkt_handshake_s2c> decode_handshake_s2c(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto hash = r.read_java_utf16be(64);
    if (!hash) return std::nullopt;
    return pkt_handshake_s2c{*hash};
}

std::optional<std::vector<std::uint8_t>> encode_chat(const pkt_chat& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::chat));
    if (!w.write_java_utf16be(p.message, 119)) return std::nullopt;
    return w.take_data();
}

std::optional<pkt_chat> decode_chat(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto msg = r.read_java_utf16be(119);
    if (!msg) return std::nullopt;
    return pkt_chat{*msg};
}

std::optional<pkt_time_update> decode_time_update(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto time = r.read_i64_be();
    if (!time) return std::nullopt;
    return pkt_time_update{*time};
}

std::optional<pkt_entity_equipment> decode_entity_equipment(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto slot = r.read_i16_be();
    const auto item_id = r.read_i16_be();
    const auto dmg = r.read_i16_be();
    if (!eid || !slot || !item_id || !dmg) return std::nullopt;
    return pkt_entity_equipment{*eid, *slot, *item_id, *dmg};
}

std::optional<pkt_spawn_position> decode_spawn_position(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    if (!x || !y || !z) return std::nullopt;
    return pkt_spawn_position{*x, *y, *z};
}

std::optional<pkt_update_health> decode_update_health(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto hp = r.read_i16_be();
    const auto food = r.read_i16_be();
    const auto sat = r.read_f32_be();
    if (!hp || !food || !sat) return std::nullopt;
    return pkt_update_health{*hp, *food, *sat};
}

std::optional<pkt_entity_velocity> decode_entity_velocity(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto vx = r.read_i16_be();
    const auto vy = r.read_i16_be();
    const auto vz = r.read_i16_be();
    if (!eid || !vx || !vy || !vz) return std::nullopt;
    return pkt_entity_velocity{*eid, *vx, *vy, *vz};
}

std::optional<pkt_destroy_entity> decode_destroy_entity(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    if (!eid) return std::nullopt;
    return pkt_destroy_entity{*eid};
}

std::optional<pkt_entity_relative_move> decode_entity_relative_move(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto dx = r.read_i8();
    const auto dy = r.read_i8();
    const auto dz = r.read_i8();
    if (!eid || !dx || !dy || !dz) return std::nullopt;
    return pkt_entity_relative_move{*eid, *dx, *dy, *dz};
}

std::optional<pkt_entity_look> decode_entity_look(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto yaw = r.read_i8();
    const auto pitch = r.read_i8();
    if (!eid || !yaw || !pitch) return std::nullopt;
    return pkt_entity_look{*eid, *yaw, *pitch};
}

std::optional<pkt_entity_look_move> decode_entity_look_move(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto dx = r.read_i8();
    const auto dy = r.read_i8();
    const auto dz = r.read_i8();
    const auto yaw = r.read_i8();
    const auto pitch = r.read_i8();
    if (!eid || !dx || !dy || !dz || !yaw || !pitch) return std::nullopt;
    return pkt_entity_look_move{*eid, *dx, *dy, *dz, *yaw, *pitch};
}

std::optional<pkt_entity_teleport> decode_entity_teleport(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto yaw = r.read_i8();
    const auto pitch = r.read_i8();
    if (!eid || !x || !y || !z || !yaw || !pitch) return std::nullopt;
    return pkt_entity_teleport{*eid, *x, *y, *z, *yaw, *pitch};
}

std::optional<pkt_named_entity_spawn> decode_named_entity_spawn(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto name = r.read_java_utf16be(16);
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto yaw = r.read_i8();
    const auto pitch = r.read_i8();
    const auto item = r.read_i16_be();
    if (!eid || !name || !x || !y || !z || !yaw || !pitch || !item) return std::nullopt;
    return pkt_named_entity_spawn{*eid, *name, *x, *y, *z, *yaw, *pitch, *item};
}

std::optional<pkt_pickup_spawn> decode_pickup_spawn(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto item_id = r.read_i16_be();
    const auto count = r.read_i8();
    const auto damage = r.read_i16_be();
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto yaw = r.read_i8();
    const auto pitch = r.read_i8();
    const auto roll = r.read_i8();
    if (!eid || !item_id || !count || !damage || !x || !y || !z || !yaw || !pitch || !roll) {
        return std::nullopt;
    }
    return pkt_pickup_spawn{*eid, *item_id, *count, *damage, *x, *y, *z, *yaw, *pitch, *roll};
}

bool skip_entity_metadata_bytes(const std::vector<std::uint8_t>& body, std::size_t start_offset) {
    if (start_offset > body.size()) return false;
    binary_reader r(body);
    if (!r.read_bytes(start_offset)) return false;
    for (std::size_t guard = 0; guard < 128U; ++guard) {
        const auto header = r.read_u8();
        if (!header) return false;
        if (*header == 0x7FU) return true;
        const std::uint8_t type = static_cast<std::uint8_t>((*header >> 5U) & 0x07U);
        switch (type) {
            case 0: if (!r.read_u8()) return false; break;
            case 1: if (!r.read_i16_be()) return false; break;
            case 2: if (!r.read_i32_be()) return false; break;
            case 3: if (!r.read_f32_be()) return false; break;
            case 4: if (!r.read_java_utf16be(64)) return false; break;
            case 5:
                if (!r.read_i16_be() || !r.read_u8() || !r.read_i16_be()) return false;
                break;
            case 6:
                if (!r.read_i32_be() || !r.read_i32_be() || !r.read_i32_be()) return false;
                break;
            default: return false;
        }
    }
    return false;
}

std::optional<pkt_new_invalid_state> decode_new_invalid_state(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto reason = r.read_i8();
    const auto mode = r.read_i8();
    if (!reason || !mode) return std::nullopt;
    return pkt_new_invalid_state{*reason, *mode};
}

std::optional<pkt_open_window> decode_open_window(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    const auto inv_type = r.read_i8();
    const auto title = r.read_java_utf16be(32);
    const auto slots = r.read_i8();
    if (!wid || !inv_type || !title || !slots) return std::nullopt;
    return pkt_open_window{*wid, *inv_type, *title, *slots};
}

std::optional<pkt_close_window> decode_close_window(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    if (!wid) return std::nullopt;
    return pkt_close_window{*wid};
}

std::optional<pkt_update_progress_bar> decode_update_progress_bar(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    const auto bar = r.read_i16_be();
    const auto val = r.read_i16_be();
    if (!wid || !bar || !val) return std::nullopt;
    return pkt_update_progress_bar{*wid, *bar, *val};
}

std::optional<pkt_player_abilities> decode_player_abilities(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto invuln = r.read_u8();
    const auto flying = r.read_u8();
    const auto allow_fly = r.read_u8();
    const auto instant = r.read_u8();
    if (!invuln || !flying || !allow_fly || !instant) return std::nullopt;
    return pkt_player_abilities{*invuln != 0U, *flying != 0U, *allow_fly != 0U, *instant != 0U};
}

std::optional<std::vector<std::uint8_t>> encode_respawn(const pkt_respawn& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::respawn));
    w.write_i32_be(p.dimension);
    w.write_i8(p.difficulty);
    w.write_i8(p.game_mode);
    w.write_i16_be(p.world_height);
    if (!w.write_java_utf16be(p.level_type, 16)) return std::nullopt;
    return w.take_data();
}

std::optional<pkt_respawn> decode_respawn(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto dim = r.read_i32_be();
    const auto diff = r.read_i8();
    const auto mode = r.read_i8();
    const auto height = r.read_i16_be();
    const auto level_type = r.read_java_utf16be(16);
    if (!dim || !diff || !mode || !height || !level_type) return std::nullopt;
    return pkt_respawn{*dim, *diff, *mode, *height, *level_type};
}

std::optional<std::vector<std::uint8_t>> encode_player_grounded(const pkt_player_grounded& p) {
    binary_writer w(2);
    w.write_u8(static_cast<std::uint8_t>(packet_id::player_grounded));
    w.write_bool(p.on_ground);
    return w.take_data();
}

std::optional<std::vector<std::uint8_t>> encode_player_position(const pkt_player_position& p) {
    binary_writer w(34);
    w.write_u8(static_cast<std::uint8_t>(packet_id::player_position));
    w.write_f64_be(p.x);
    w.write_f64_be(p.y);
    w.write_f64_be(p.stance);
    w.write_f64_be(p.z);
    w.write_bool(p.on_ground);
    return w.take_data();
}

std::optional<std::vector<std::uint8_t>> encode_player_look(const pkt_player_look& p) {
    binary_writer w(10);
    w.write_u8(static_cast<std::uint8_t>(packet_id::player_look));
    w.write_f32_be(p.yaw);
    w.write_f32_be(p.pitch);
    w.write_bool(p.on_ground);
    return w.take_data();
}

std::optional<std::vector<std::uint8_t>> encode_player_position_look(
    const pkt_player_position_look& p) {
    binary_writer w(42);
    w.write_u8(static_cast<std::uint8_t>(packet_id::player_position_look));
    w.write_f64_be(p.x);
    w.write_f64_be(p.stance);
    w.write_f64_be(p.y);
    w.write_f64_be(p.z);
    w.write_f32_be(p.yaw);
    w.write_f32_be(p.pitch);
    w.write_bool(p.on_ground);
    return w.take_data();
}

std::optional<pkt_player_position_look> decode_player_position_look(
    const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_f64_be();
    const auto stance = r.read_f64_be();
    const auto y = r.read_f64_be();
    const auto z = r.read_f64_be();
    const auto yaw = r.read_f32_be();
    const auto pitch = r.read_f32_be();
    const auto on_ground = r.read_bool();
    if (!x || !stance || !y || !z || !yaw || !pitch || !on_ground) {
        return std::nullopt;
    }
    return pkt_player_position_look{*x, *stance, *y, *z, *yaw, *pitch, *on_ground};
}

std::optional<std::vector<std::uint8_t>> encode_player_digging(const pkt_player_digging& p) {
    binary_writer w(12);
    w.write_u8(static_cast<std::uint8_t>(packet_id::player_digging));
    w.write_i8(p.status);
    w.write_i32_be(p.x);
    w.write_u8(p.y);
    w.write_i32_be(p.z);
    w.write_i8(p.face);
    return w.take_data();
}


std::optional<std::vector<std::uint8_t>> encode_player_block_placement(
    const pkt_player_block_placement& p) {
    binary_writer w(16);
    w.write_u8(static_cast<std::uint8_t>(packet_id::player_block_placement));
    w.write_i32_be(p.x);
    w.write_u8(p.y);
    w.write_i32_be(p.z);
    w.write_i8(p.direction);
    w.write_i16_be(p.item_id);
    if (p.item_id >= 0) {
        w.write_i8(p.count);
        w.write_i16_be(p.damage);
        if (is_nbt_slot_item_125(p.item_id)) {
            w.write_i16_be(-1);
        }
    }
    return w.take_data();
}

std::optional<std::vector<std::uint8_t>> encode_held_item_change(const pkt_held_item_change& p) {
    binary_writer w(3);
    w.write_u8(static_cast<std::uint8_t>(packet_id::held_item_change));
    w.write_i16_be(p.slot_id);
    return w.take_data();
}

std::optional<std::vector<std::uint8_t>> encode_animation(const pkt_animation& p) {
    binary_writer w(6);
    w.write_u8(static_cast<std::uint8_t>(packet_id::animation));
    w.write_i32_be(p.entity_id);
    w.write_i8(p.animate);
    return w.take_data();
}

std::optional<pkt_animation> decode_animation(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto anim = r.read_i8();
    if (!eid || !anim) return std::nullopt;
    return pkt_animation{*eid, *anim};
}

std::optional<pkt_pre_chunk> decode_pre_chunk(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto mode = r.read_bool();
    if (!x || !z || !mode) return std::nullopt;
    return pkt_pre_chunk{*x, *z, *mode};
}

std::optional<pkt_map_chunk> decode_map_chunk(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto ground_up = r.read_bool();
    const auto primary = r.read_u16_be();
    const auto add = r.read_u16_be();
    const auto comp_size = r.read_i32_be();
    const auto unused = r.read_i32_be();
    if (!x || !z || !ground_up || !primary || !add || !comp_size || !unused || *comp_size < 0) {
        return std::nullopt;
    }
    const auto data = r.read_bytes(static_cast<std::size_t>(*comp_size));
    if (!data) return std::nullopt;
    return pkt_map_chunk{*x, *z, *ground_up, *primary, *add, *data};
}

std::optional<pkt_multi_block_change> decode_multi_block_change(
    const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto cx = r.read_i32_be();
    const auto cz = r.read_i32_be();
    const auto count = r.read_i16_be();
    const auto data_size = r.read_i32_be();
    if (!cx || !cz || !count || !data_size || *count < 0 || *data_size < 0) {
        return std::nullopt;
    }
    const auto expected_bytes = static_cast<std::size_t>(*count) * 4U;
    if (static_cast<std::size_t>(*data_size) != expected_bytes || r.remaining() < expected_bytes) {
        return std::nullopt;
    }
    pkt_multi_block_change out{*cx, *cz, {}};
    out.records.reserve(static_cast<std::size_t>(*count));
    for (int i = 0; i < *count; ++i) {
        const auto raw_i = r.read_i32_be();
        if (!raw_i) return std::nullopt;
        const auto raw = static_cast<std::uint32_t>(*raw_i);
        multi_block_record rec;
        rec.local_x = static_cast<std::uint8_t>((raw >> 28U) & 0x0FU);
        rec.local_z = static_cast<std::uint8_t>((raw >> 24U) & 0x0FU);
        rec.y = static_cast<std::uint8_t>((raw >> 16U) & 0xFFU);
        rec.block_id = static_cast<std::uint16_t>((raw >> 4U) & 0x0FFFU);
        rec.metadata = static_cast<std::uint8_t>(raw & 0x0FU);
        out.records.push_back(rec);
    }
    return out;
}

std::optional<pkt_block_change> decode_block_change(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto y = r.read_i8();
    const auto z = r.read_i32_be();
    const auto type = r.read_i8();
    const auto meta = r.read_i8();
    if (!x || !y || !z || !type || !meta) return std::nullopt;
    return pkt_block_change{*x, *y, *z, *type, *meta};
}

bool is_nbt_slot_item_125(std::int16_t item_id) noexcept {
    return (item_id >= 256 && item_id <= 259) ||
           item_id == 261 ||
           (item_id >= 267 && item_id <= 279) ||
           (item_id >= 283 && item_id <= 286) ||
           (item_id >= 290 && item_id <= 294) ||
           (item_id >= 298 && item_id <= 317) ||
           item_id == 346 ||
           item_id == 359;
}

std::optional<pkt_set_slot> decode_set_slot(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    const auto slot = r.read_i16_be();
    const auto item_id = r.read_i16_be();
    if (!wid || !slot || !item_id) return std::nullopt;
    pkt_set_slot out{*wid, *slot, *item_id, 0, 0, {}};
    if (*item_id >= 0) {
        const auto cnt = r.read_i8();
        const auto dmg = r.read_i16_be();
        if (!cnt || !dmg) return std::nullopt;
        out.count = *cnt;
        out.damage = *dmg;
        if (is_nbt_slot_item_125(*item_id)) {
            const auto nbt_len = r.read_i16_be();
            if (!nbt_len) return std::nullopt;
            if (*nbt_len >= 0) {
                const auto raw = r.read_bytes(static_cast<std::size_t>(*nbt_len));
                if (!raw) return std::nullopt;
                out.nbt_data = *raw;
            }
        }
    }
    return out;
}

std::optional<pkt_set_window_items> decode_set_window_items(
    const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    const auto count = r.read_i16_be();
    if (!wid || !count || *count < 0) return std::nullopt;
    pkt_set_window_items out{*wid, {}};
    out.items.reserve(static_cast<std::size_t>(*count));
    for (std::int16_t i = 0; i < *count; ++i) {
        const auto item_id = r.read_i16_be();
        if (!item_id) return std::nullopt;
        slot_item slot{*item_id, 0, 0, {}};
        if (*item_id >= 0) {
            const auto cnt = r.read_i8();
            const auto dmg = r.read_i16_be();
            if (!cnt || !dmg) return std::nullopt;
            slot.count = *cnt;
            slot.damage = *dmg;
            if (is_nbt_slot_item_125(*item_id)) {
                const auto nbt_len = r.read_i16_be();
                if (!nbt_len) return std::nullopt;
                if (*nbt_len >= 0) {
                    const auto raw = r.read_bytes(static_cast<std::size_t>(*nbt_len));
                    if (!raw) return std::nullopt;
                    slot.nbt_data = *raw;
                }
            }
        }
        out.items.push_back(std::move(slot));
    }
    return out;
}

std::optional<pkt_update_sign> decode_update_sign(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto y = r.read_i16_be();
    const auto z = r.read_i32_be();
    if (!x || !y || !z) return std::nullopt;
    pkt_update_sign out{*x, *y, *z, {}};
    for (int i = 0; i < 4; ++i) {
        const auto line = r.read_java_utf16be(15);
        if (!line) return std::nullopt;
        out.lines[i] = *line;
    }
    return out;
}

std::optional<pkt_plugin_message> decode_plugin_message(
    const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto channel = r.read_java_utf16be(16);
    const auto len = r.read_i16_be();
    if (!channel || !len || *len < 0) return std::nullopt;
    const auto data = r.read_bytes(static_cast<std::size_t>(*len));
    if (!data) return std::nullopt;
    return pkt_plugin_message{*channel, *data};
}

std::vector<std::uint8_t> encode_server_list_ping() {
    return {static_cast<std::uint8_t>(packet_id::server_list_ping)};
}

std::optional<std::vector<std::uint8_t>> encode_disconnect(const pkt_disconnect& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::disconnect));
    if (!w.write_java_utf16be(p.reason, 256)) return std::nullopt;
    return w.take_data();
}

std::optional<pkt_disconnect> decode_disconnect(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto reason = r.read_java_utf16be(256);
    if (!reason) return std::nullopt;
    return pkt_disconnect{*reason};
}


std::optional<std::vector<std::uint8_t>> encode_window_click(const pkt_window_click& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::window_click));
    w.write_i8(p.window_id);
    w.write_i16_be(p.slot);
    w.write_i8(p.right_click);
    w.write_i16_be(p.action_number);
    w.write_bool(p.shift);
    w.write_i16_be(p.item_id);
    if (p.item_id >= 0) {
        w.write_i8(p.item_count);
        w.write_i16_be(p.item_damage);
        if (is_nbt_slot_item_125(p.item_id)) {
            w.write_i16_be(-1);
        }
    }
    return w.take_data();
}


std::optional<std::vector<std::uint8_t>> encode_use_entity(const pkt_use_entity& p) {
    binary_writer w(10);
    w.write_u8(static_cast<std::uint8_t>(packet_id::use_entity));
    w.write_i32_be(p.user_id);
    w.write_i32_be(p.target_id);
    w.write_bool(p.left_click);
    return w.take_data();
}

std::optional<pkt_use_entity> decode_use_entity(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto user_id = r.read_i32_be();
    const auto target_id = r.read_i32_be();
    const auto left_click = r.read_bool();
    if (!user_id || !target_id || !left_click) return std::nullopt;
    return pkt_use_entity{*user_id, *target_id, *left_click};
}

std::optional<pkt_use_bed> decode_use_bed(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto in_bed = r.read_i8();
    const auto x = r.read_i32_be();
    const auto y = r.read_i8();
    const auto z = r.read_i32_be();
    if (!eid || !in_bed || !x || !y || !z) return std::nullopt;
    return pkt_use_bed{*eid, *in_bed, *x, *y, *z};
}

std::optional<std::vector<std::uint8_t>> encode_entity_action(const pkt_entity_action& p) {
    binary_writer w(6);
    w.write_u8(static_cast<std::uint8_t>(packet_id::entity_action));
    w.write_i32_be(p.entity_id);
    w.write_i8(p.action);
    return w.take_data();
}

std::optional<pkt_entity_action> decode_entity_action(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto action = r.read_i8();
    if (!eid || !action) return std::nullopt;
    return pkt_entity_action{*eid, *action};
}

std::optional<pkt_collect_item> decode_collect_item(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto collected = r.read_i32_be();
    const auto collector = r.read_i32_be();
    if (!collected || !collector) return std::nullopt;
    return pkt_collect_item{*collected, *collector};
}

std::optional<pkt_spawn_object> decode_spawn_object(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto type = r.read_i8();
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto thrower = r.read_i32_be();
    if (!eid || !type || !x || !y || !z || !thrower) return std::nullopt;
    pkt_spawn_object out{*eid, *type, *x, *y, *z, *thrower, 0, 0, 0};
    if (*thrower > 0) {
        const auto vx = r.read_i16_be();
        const auto vy = r.read_i16_be();
        const auto vz = r.read_i16_be();
        if (!vx || !vy || !vz) return std::nullopt;
        out.vx = *vx;
        out.vy = *vy;
        out.vz = *vz;
    }
    return out;
}

std::optional<pkt_spawn_painting> decode_spawn_painting(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto title = r.read_java_utf16be(32);
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto dir = r.read_i32_be();
    if (!eid || !title || !x || !y || !z || !dir) return std::nullopt;
    return pkt_spawn_painting{*eid, *title, *x, *y, *z, *dir};
}

std::optional<pkt_spawn_exp_orb> decode_spawn_exp_orb(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    const auto count = r.read_i16_be();
    if (!eid || !x || !y || !z || !count) return std::nullopt;
    return pkt_spawn_exp_orb{*eid, *x, *y, *z, *count};
}

std::optional<pkt_entity> decode_entity(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    if (!eid) return std::nullopt;
    return pkt_entity{*eid};
}

std::optional<pkt_entity_head_look> decode_entity_head_look(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto yaw = r.read_i8();
    if (!eid || !yaw) return std::nullopt;
    return pkt_entity_head_look{*eid, *yaw};
}

std::optional<pkt_entity_status> decode_entity_status(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto status = r.read_i8();
    if (!eid || !status) return std::nullopt;
    return pkt_entity_status{*eid, *status};
}

std::optional<pkt_attach_entity> decode_attach_entity(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto vid = r.read_i32_be();
    if (!eid || !vid) return std::nullopt;
    return pkt_attach_entity{*eid, *vid};
}

std::optional<pkt_entity_effect> decode_entity_effect(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto effect_id = r.read_i8();
    const auto amp = r.read_i8();
    const auto dur = r.read_i16_be();
    if (!eid || !effect_id || !amp || !dur) return std::nullopt;
    return pkt_entity_effect{*eid, *effect_id, *amp, *dur};
}

std::optional<pkt_remove_entity_effect> decode_remove_entity_effect(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto effect_id = r.read_i8();
    if (!eid || !effect_id) return std::nullopt;
    return pkt_remove_entity_effect{*eid, *effect_id};
}

std::optional<pkt_set_experience> decode_set_experience(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto bar = r.read_f32_be();
    const auto level = r.read_i16_be();
    const auto total = r.read_i16_be();
    if (!bar || !level || !total) return std::nullopt;
    return pkt_set_experience{*bar, *level, *total};
}

std::optional<pkt_block_action> decode_block_action(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto y = r.read_i16_be();
    const auto z = r.read_i32_be();
    const auto b1 = r.read_i8();
    const auto b2 = r.read_i8();
    if (!x || !y || !z || !b1 || !b2) return std::nullopt;
    return pkt_block_action{*x, *y, *z, *b1, *b2};
}

std::optional<pkt_explosion> decode_explosion(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_f64_be();
    const auto y = r.read_f64_be();
    const auto z = r.read_f64_be();
    const auto radius = r.read_f32_be();
    const auto count = r.read_i32_be();
    if (!x || !y || !z || !radius || !count || *count < 0) return std::nullopt;
    pkt_explosion out{*x, *y, *z, *radius, {}};
    out.records.reserve(static_cast<std::size_t>(*count));
    for (std::int32_t i = 0; i < *count; ++i) {
        const auto dx = r.read_i8();
        const auto dy = r.read_i8();
        const auto dz = r.read_i8();
        if (!dx || !dy || !dz) return std::nullopt;
        out.records.push_back(explosion_offset{*dx, *dy, *dz});
    }
    return out;
}

std::optional<pkt_sound_effect> decode_sound_effect(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto x = r.read_i32_be();
    const auto y = r.read_i8();
    const auto z = r.read_i32_be();
    const auto data = r.read_i32_be();
    if (!eid || !x || !y || !z || !data) return std::nullopt;
    return pkt_sound_effect{*eid, *x, *y, *z, *data};
}

std::optional<pkt_thunderbolt> decode_thunderbolt(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto eid = r.read_i32_be();
    const auto unknown = r.read_i8();
    const auto x = r.read_i32_be();
    const auto y = r.read_i32_be();
    const auto z = r.read_i32_be();
    if (!eid || !unknown || !x || !y || !z) return std::nullopt;
    return pkt_thunderbolt{*eid, *unknown, *x, *y, *z};
}

std::optional<std::vector<std::uint8_t>> encode_confirm_transaction(const pkt_confirm_transaction& p) {
    binary_writer w(5);
    w.write_u8(static_cast<std::uint8_t>(packet_id::confirm_transaction));
    w.write_i8(p.window_id);
    w.write_i16_be(p.action_number);
    w.write_bool(p.accepted);
    return w.take_data();
}

std::optional<pkt_confirm_transaction> decode_confirm_transaction(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    const auto action = r.read_i16_be();
    const auto accepted = r.read_bool();
    if (!wid || !action || !accepted) return std::nullopt;
    return pkt_confirm_transaction{*wid, *action, *accepted};
}

std::optional<std::vector<std::uint8_t>> encode_creative_inventory_action(
    const pkt_creative_inventory_action& p) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(packet_id::creative_inventory_action));
    w.write_i16_be(p.slot);
    w.write_i16_be(p.item.item_id);
    if (p.item.item_id >= 0) {
        w.write_i8(p.item.count);
        w.write_i16_be(p.item.damage);
        if (is_nbt_slot_item_125(p.item.item_id)) {
            if (p.item.nbt_data.empty()) {
                w.write_i16_be(-1);
            } else {
                w.write_i16_be(static_cast<std::int16_t>(p.item.nbt_data.size()));
                w.write_bytes(p.item.nbt_data.data(), p.item.nbt_data.size());
            }
        }
    }
    return w.take_data();
}

std::optional<pkt_creative_inventory_action> decode_creative_inventory_action(
    const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto slot = r.read_i16_be();
    const auto item_id = r.read_i16_be();
    if (!slot || !item_id) return std::nullopt;
    pkt_creative_inventory_action out{*slot, {}};
    out.item.item_id = *item_id;
    if (*item_id >= 0) {
        const auto cnt = r.read_i8();
        const auto dmg = r.read_i16_be();
        if (!cnt || !dmg) return std::nullopt;
        out.item.count = *cnt;
        out.item.damage = *dmg;
        if (is_nbt_slot_item_125(*item_id)) {
            const auto nbt_len = r.read_i16_be();
            if (!nbt_len) return std::nullopt;
            if (*nbt_len > 0) {
                const auto blob = r.read_bytes(static_cast<std::size_t>(*nbt_len));
                if (!blob) return std::nullopt;
                out.item.nbt_data = *blob;
            }
        }
    }
    return out;
}

std::optional<std::vector<std::uint8_t>> encode_enchant_item(const pkt_enchant_item& p) {
    binary_writer w(3);
    w.write_u8(static_cast<std::uint8_t>(packet_id::enchant_item));
    w.write_i8(p.window_id);
    w.write_i8(p.enchantment);
    return w.take_data();
}

std::optional<pkt_enchant_item> decode_enchant_item(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto wid = r.read_i8();
    const auto ench = r.read_i8();
    if (!wid || !ench) return std::nullopt;
    return pkt_enchant_item{*wid, *ench};
}

std::optional<pkt_item_data> decode_item_data(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto type = r.read_i16_be();
    const auto id = r.read_i16_be();
    const auto len = r.read_u8();
    if (!type || !id || !len) return std::nullopt;
    pkt_item_data out{*type, *id, {}};
    if (*len > 0U) {
        const auto data = r.read_bytes(static_cast<std::size_t>(*len));
        if (!data) return std::nullopt;
        out.data = *data;
    }
    return out;
}

std::optional<pkt_update_tile_entity> decode_update_tile_entity(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto x = r.read_i32_be();
    const auto y = r.read_i16_be();
    const auto z = r.read_i32_be();
    const auto action = r.read_i8();
    const auto c1 = r.read_i32_be();
    const auto c2 = r.read_i32_be();
    const auto c3 = r.read_i32_be();
    if (!x || !y || !z || !action || !c1 || !c2 || !c3) return std::nullopt;
    return pkt_update_tile_entity{*x, *y, *z, *action, *c1, *c2, *c3};
}

std::optional<pkt_increment_statistic> decode_increment_statistic(const std::vector<std::uint8_t>& body) {
    binary_reader r(body);
    const auto stat_id = r.read_i32_be();
    const auto amount = r.read_i8();
    if (!stat_id || !amount) return std::nullopt;
    return pkt_increment_statistic{*stat_id, *amount};
}

}  // namespace mc125::protocol
