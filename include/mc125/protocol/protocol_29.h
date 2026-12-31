#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mc125::protocol {

constexpr std::int32_t protocol_version_125 = 29;

enum class packet_id : std::uint8_t {
    keep_alive = 0x00,
    login = 0x01,
    handshake = 0x02,
    chat = 0x03,
    time_update = 0x04,
    entity_equipment = 0x05,
    spawn_position = 0x06,
    use_entity = 0x07,
    update_health = 0x08,
    respawn = 0x09,
    player_grounded = 0x0A,
    player_position = 0x0B,
    player_look = 0x0C,
    player_position_look = 0x0D,
    player_digging = 0x0E,
    player_block_placement = 0x0F,
    held_item_change = 0x10,
    use_bed = 0x11,
    animation = 0x12,
    entity_action = 0x13,
    named_entity_spawn = 0x14,
    pickup_spawn = 0x15,
    collect_item = 0x16,
    spawn_object = 0x17,
    mob_spawn = 0x18,
    spawn_painting = 0x19,
    spawn_exp_orb = 0x1A,
    entity_velocity = 0x1C,
    destroy_entity = 0x1D,
    entity = 0x1E,
    entity_relative_move = 0x1F,
    entity_look = 0x20,
    entity_look_move = 0x21,
    entity_teleport = 0x22,
    entity_head_look = 0x23,
    entity_status = 0x26,
    attach_entity = 0x27,
    entity_metadata = 0x28,
    entity_effect = 0x29,
    remove_entity_effect = 0x2A,
    set_experience = 0x2B,
    pre_chunk = 0x32,
    map_chunk = 0x33,
    multi_block_change = 0x34,
    block_change = 0x35,
    block_action = 0x36,
    explosion = 0x3C,
    sound_effect = 0x3D,
    new_invalid_state = 0x46,
    thunderbolt = 0x47,
    open_window = 0x64,
    close_window = 0x65,
    window_click = 0x66,
    set_slot = 0x67,
    set_window_items = 0x68,
    update_progress_bar = 0x69,
    confirm_transaction = 0x6A,
    creative_inventory_action = 0x6B,
    enchant_item = 0x6C,
    update_sign = 0x82,
    item_data = 0x83,
    update_tile_entity = 0x84,
    increment_statistic = 0xC8,
    player_list_item = 0xC9,
    player_abilities = 0xCA,
    plugin_message = 0xFA,
    server_list_ping = 0xFE,
    disconnect = 0xFF
};

struct pkt_keep_alive {
    std::int32_t keep_alive_id{0};
};

struct pkt_login_request {
    std::int32_t protocol_version{protocol_version_125};
    std::string username;
    std::string level_type;
    std::int32_t server_mode{0};
    std::int32_t dimension{0};
    std::int8_t difficulty{0};
    std::uint8_t world_height{0};
    std::uint8_t max_players{0};
};

struct pkt_handshake_c2s {
    std::string username_and_host;
};

struct pkt_handshake_s2c {
    std::string connection_hash;
};

struct pkt_chat {
    std::string message;
};

struct pkt_time_update {
    std::int64_t time{0};
};

struct pkt_entity_equipment {
    std::int32_t entity_id{0};
    std::int16_t slot{0};
    std::int16_t item_id{-1};
    std::int16_t damage{0};
};

struct pkt_spawn_position {
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
};

struct pkt_update_health {
    std::int16_t health{20};
    std::int16_t food{20};
    float food_saturation{5.0F};
};

struct pkt_entity_velocity {
    std::int32_t entity_id{0};
    std::int16_t vx{0};
    std::int16_t vy{0};
    std::int16_t vz{0};
};

struct pkt_destroy_entity {
    std::int32_t entity_id{0};
};

struct pkt_entity_relative_move {
    std::int32_t entity_id{0};
    std::int8_t dx{0};
    std::int8_t dy{0};
    std::int8_t dz{0};
};

struct pkt_entity_look {
    std::int32_t entity_id{0};
    std::int8_t yaw{0};
    std::int8_t pitch{0};
};

struct pkt_entity_look_move {
    std::int32_t entity_id{0};
    std::int8_t dx{0};
    std::int8_t dy{0};
    std::int8_t dz{0};
    std::int8_t yaw{0};
    std::int8_t pitch{0};
};

struct pkt_entity_teleport {
    std::int32_t entity_id{0};
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int8_t yaw{0};
    std::int8_t pitch{0};
};

struct pkt_named_entity_spawn {
    std::int32_t entity_id{0};
    std::string username;
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int8_t yaw{0};
    std::int8_t pitch{0};
    std::int16_t current_item{0};
};

struct pkt_pickup_spawn {
    std::int32_t entity_id{0};
    std::int16_t item_id{0};
    std::int8_t count{0};
    std::int16_t damage{0};
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int8_t yaw{0};
    std::int8_t pitch{0};
    std::int8_t roll{0};
};

struct pkt_new_invalid_state {
    std::int8_t reason{0};
    std::int8_t game_mode{0};
};

struct pkt_open_window {
    std::int8_t window_id{0};
    std::int8_t inventory_type{0};
    std::string title;
    std::int8_t slots{0};
};

struct pkt_close_window {
    std::int8_t window_id{0};
};

struct pkt_update_progress_bar {
    std::int8_t window_id{0};
    std::int16_t progress_bar{0};
    std::int16_t value{0};
};

struct pkt_player_abilities {
    bool invulnerable{false};
    bool flying{false};
    bool allow_flying{false};
    bool instant_destroy{false};
};

struct pkt_respawn {
    std::int32_t dimension{0};
    std::int8_t difficulty{0};
    std::int8_t game_mode{0};
    std::int16_t world_height{256};
    std::string level_type;
};

struct pkt_player_grounded {
    bool on_ground{false};
};

struct pkt_player_position {
    double x{0.0};
    double y{0.0};
    double stance{0.0};
    double z{0.0};
    bool on_ground{false};
};

struct pkt_player_look {
    float yaw{0.0F};
    float pitch{0.0F};
    bool on_ground{false};
};

struct pkt_player_position_look {
    double x{0.0};
    double stance{0.0};
    double y{0.0};
    double z{0.0};
    float yaw{0.0F};
    float pitch{0.0F};
    bool on_ground{false};
};

struct pkt_player_digging {
    std::int8_t status{0};
    std::int32_t x{0};
    std::uint8_t y{0};
    std::int32_t z{0};
    std::int8_t face{0};
};

struct pkt_player_block_placement {
    std::int32_t x{0};
    std::uint8_t y{0};
    std::int32_t z{0};
    std::int8_t direction{0};
    std::int16_t item_id{-1};
    std::int8_t count{0};
    std::int16_t damage{0};
};

struct pkt_held_item_change {
    std::int16_t slot_id{0};
};

struct pkt_animation {
    std::int32_t entity_id{0};
    std::int8_t animate{0};
};

struct pkt_pre_chunk {
    std::int32_t x{0};
    std::int32_t z{0};
    bool mode{false};
};

struct pkt_map_chunk {
    std::int32_t x{0};
    std::int32_t z{0};
    bool ground_up_continuous{false};
    std::uint16_t primary_bitmap{0};
    std::uint16_t add_bitmap{0};
    std::vector<std::uint8_t> compressed_data;
};

struct multi_block_record {
    std::uint8_t local_x{0};
    std::uint8_t y{0};
    std::uint8_t local_z{0};
    std::uint16_t block_id{0};
    std::uint8_t metadata{0};
};

struct pkt_multi_block_change {
    std::int32_t chunk_x{0};
    std::int32_t chunk_z{0};
    std::vector<multi_block_record> records;
};

struct pkt_block_change {
    std::int32_t x{0};
    std::int8_t y{0};
    std::int32_t z{0};
    std::int8_t block_type{0};
    std::int8_t metadata{0};
};

struct pkt_window_click {
    std::int8_t window_id{0};
    std::int16_t slot{0};
    std::int8_t right_click{0};
    std::int16_t action_number{0};
    bool shift{false};
    std::int16_t item_id{-1};
    std::int8_t item_count{0};
    std::int16_t item_damage{0};
};

struct pkt_set_slot {
    std::int8_t window_id{0};
    std::int16_t slot{0};
    std::int16_t item_id{-1};
    std::int8_t count{0};
    std::int16_t damage{0};
    std::vector<std::uint8_t> nbt_data;
};

struct slot_item {
    std::int16_t item_id{-1};
    std::int8_t count{0};
    std::int16_t damage{0};
    std::vector<std::uint8_t> nbt_data;
};

[[nodiscard]] bool is_nbt_slot_item_125(std::int16_t item_id) noexcept;

struct pkt_set_window_items {
    std::int8_t window_id{0};
    std::vector<slot_item> items;
};

struct pkt_update_sign {
    std::int32_t x{0};
    std::int16_t y{0};
    std::int32_t z{0};
    std::string lines[4];
};

struct pkt_plugin_message {
    std::string channel;
    std::vector<std::uint8_t> data;
};

struct pkt_server_list_ping {};

struct pkt_disconnect {
    std::string reason;
};

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_keep_alive(const pkt_keep_alive& p);
[[nodiscard]] std::optional<pkt_keep_alive> decode_keep_alive(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_login_request(const pkt_login_request& p);
[[nodiscard]] std::optional<pkt_login_request> decode_login_response(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_handshake_c2s(const pkt_handshake_c2s& p);
[[nodiscard]] std::optional<pkt_handshake_s2c> decode_handshake_s2c(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_chat(const pkt_chat& p);
[[nodiscard]] std::optional<pkt_chat> decode_chat(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<pkt_time_update> decode_time_update(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_equipment> decode_entity_equipment(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_spawn_position> decode_spawn_position(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_update_health> decode_update_health(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_velocity> decode_entity_velocity(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_destroy_entity> decode_destroy_entity(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_relative_move> decode_entity_relative_move(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_look> decode_entity_look(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_look_move> decode_entity_look_move(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_teleport> decode_entity_teleport(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_named_entity_spawn> decode_named_entity_spawn(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_pickup_spawn> decode_pickup_spawn(const std::vector<std::uint8_t>& body);
[[nodiscard]] bool skip_entity_metadata_bytes(const std::vector<std::uint8_t>& body, std::size_t start_offset);
[[nodiscard]] std::optional<pkt_new_invalid_state> decode_new_invalid_state(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_open_window> decode_open_window(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_close_window> decode_close_window(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_update_progress_bar> decode_update_progress_bar(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_player_abilities> decode_player_abilities(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_respawn(const pkt_respawn& p);
[[nodiscard]] std::optional<pkt_respawn> decode_respawn(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_player_grounded(const pkt_player_grounded& p);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_player_position(const pkt_player_position& p);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_player_look(const pkt_player_look& p);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_player_position_look(
    const pkt_player_position_look& p);
[[nodiscard]] std::optional<pkt_player_position_look> decode_player_position_look(
    const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_player_digging(const pkt_player_digging& p);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_player_block_placement(
    const pkt_player_block_placement& p);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_held_item_change(const pkt_held_item_change& p);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_animation(const pkt_animation& p);
[[nodiscard]] std::optional<pkt_animation> decode_animation(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<pkt_pre_chunk> decode_pre_chunk(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_map_chunk> decode_map_chunk(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_multi_block_change> decode_multi_block_change(
    const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_block_change> decode_block_change(const std::vector<std::uint8_t>& body);
struct pkt_use_entity {
    std::int32_t user_id{0};
    std::int32_t target_id{0};
    bool left_click{false};
};

struct pkt_use_bed {
    std::int32_t entity_id{0};
    std::int8_t in_bed{0};
    std::int32_t x{0};
    std::int8_t y{0};
    std::int32_t z{0};
};

struct pkt_entity_action {
    std::int32_t entity_id{0};
    std::int8_t action{0};
};

struct pkt_collect_item {
    std::int32_t collected_id{0};
    std::int32_t collector_id{0};
};

struct pkt_spawn_object {
    std::int32_t entity_id{0};
    std::int8_t type{0};
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int32_t thrower_id{0};
    std::int16_t vx{0};
    std::int16_t vy{0};
    std::int16_t vz{0};
};

struct pkt_spawn_painting {
    std::int32_t entity_id{0};
    std::string title;
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int32_t direction{0};
};

struct pkt_spawn_exp_orb {
    std::int32_t entity_id{0};
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int16_t count{0};
};

struct pkt_entity {
    std::int32_t entity_id{0};
};

struct pkt_entity_head_look {
    std::int32_t entity_id{0};
    std::int8_t head_yaw{0};
};

struct pkt_entity_status {
    std::int32_t entity_id{0};
    std::int8_t status{0};
};

struct pkt_attach_entity {
    std::int32_t entity_id{0};
    std::int32_t vehicle_id{0};
};

struct pkt_entity_effect {
    std::int32_t entity_id{0};
    std::int8_t effect_id{0};
    std::int8_t amplifier{0};
    std::int16_t duration{0};
};

struct pkt_remove_entity_effect {
    std::int32_t entity_id{0};
    std::int8_t effect_id{0};
};

struct pkt_set_experience {
    float bar{0.0F};
    std::int16_t level{0};
    std::int16_t total{0};
};

struct pkt_block_action {
    std::int32_t x{0};
    std::int16_t y{0};
    std::int32_t z{0};
    std::int8_t byte1{0};
    std::int8_t byte2{0};
};

struct explosion_offset {
    std::int8_t dx{0};
    std::int8_t dy{0};
    std::int8_t dz{0};
};

struct pkt_explosion {
    double x{0.0};
    double y{0.0};
    double z{0.0};
    float radius{0.0F};
    std::vector<explosion_offset> records;
};

struct pkt_sound_effect {
    std::int32_t effect_id{0};
    std::int32_t x{0};
    std::int8_t y{0};
    std::int32_t z{0};
    std::int32_t data{0};
};

struct pkt_thunderbolt {
    std::int32_t entity_id{0};
    std::int8_t unknown{0};
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
};

struct pkt_confirm_transaction {
    std::int8_t window_id{0};
    std::int16_t action_number{0};
    bool accepted{false};
};

struct pkt_creative_inventory_action {
    std::int16_t slot{0};
    slot_item item;
};

struct pkt_enchant_item {
    std::int8_t window_id{0};
    std::int8_t enchantment{0};
};

struct pkt_item_data {
    std::int16_t item_type{0};
    std::int16_t item_id{0};
    std::vector<std::uint8_t> data;
};

struct pkt_update_tile_entity {
    std::int32_t x{0};
    std::int16_t y{0};
    std::int32_t z{0};
    std::int8_t action{0};
    std::int32_t custom1{0};
    std::int32_t custom2{0};
    std::int32_t custom3{0};
};

struct pkt_increment_statistic {
    std::int32_t statistic_id{0};
    std::int8_t amount{0};
};

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_use_entity(const pkt_use_entity& p);
[[nodiscard]] std::optional<pkt_use_entity> decode_use_entity(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_use_bed> decode_use_bed(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_entity_action(const pkt_entity_action& p);
[[nodiscard]] std::optional<pkt_entity_action> decode_entity_action(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_collect_item> decode_collect_item(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_spawn_object> decode_spawn_object(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_spawn_painting> decode_spawn_painting(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_spawn_exp_orb> decode_spawn_exp_orb(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity> decode_entity(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_head_look> decode_entity_head_look(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_status> decode_entity_status(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_attach_entity> decode_attach_entity(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_entity_effect> decode_entity_effect(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_remove_entity_effect> decode_remove_entity_effect(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_set_experience> decode_set_experience(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_block_action> decode_block_action(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_explosion> decode_explosion(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_sound_effect> decode_sound_effect(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_thunderbolt> decode_thunderbolt(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_confirm_transaction(const pkt_confirm_transaction& p);
[[nodiscard]] std::optional<pkt_confirm_transaction> decode_confirm_transaction(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_creative_inventory_action(const pkt_creative_inventory_action& p);
[[nodiscard]] std::optional<pkt_creative_inventory_action> decode_creative_inventory_action(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_enchant_item(const pkt_enchant_item& p);
[[nodiscard]] std::optional<pkt_enchant_item> decode_enchant_item(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_item_data> decode_item_data(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_update_tile_entity> decode_update_tile_entity(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_increment_statistic> decode_increment_statistic(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_window_click(const pkt_window_click& p);
[[nodiscard]] std::optional<pkt_set_slot> decode_set_slot(const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_set_window_items> decode_set_window_items(
    const std::vector<std::uint8_t>& body);
[[nodiscard]] std::optional<pkt_update_sign> decode_update_sign(const std::vector<std::uint8_t>& body);

[[nodiscard]] std::optional<pkt_plugin_message> decode_plugin_message(
    const std::vector<std::uint8_t>& body);

[[nodiscard]] std::vector<std::uint8_t> encode_server_list_ping();
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_disconnect(const pkt_disconnect& p);
[[nodiscard]] std::optional<pkt_disconnect> decode_disconnect(const std::vector<std::uint8_t>& body);

}  // namespace mc125::protocol
