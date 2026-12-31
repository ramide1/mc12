#include "mc125/protocol/protocol_29.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace {

using namespace mc125::protocol;

TEST(Protocol29Test, HandshakeAndLoginGoldenLayout) {
    const auto hs = encode_handshake_c2s(pkt_handshake_c2s{"Steve;localhost:25565"});
    ASSERT_TRUE(hs.has_value());
    EXPECT_EQ((*hs)[0], 0x02U);

    const auto login = encode_login_request(pkt_login_request{
        protocol_version_125, "Steve", "", 0, 0, 0, 0, 0});
    ASSERT_TRUE(login.has_value());
    EXPECT_EQ((*login)[0], 0x01U);
    EXPECT_EQ((*login)[1], 0x00U);
    EXPECT_EQ((*login)[2], 0x00U);
    EXPECT_EQ((*login)[3], 0x00U);
    EXPECT_EQ((*login)[4], 0x1DU);
}

TEST(Protocol29Test, KeepAliveChatAndDisconnectRoundTrip) {
    const auto ka = encode_keep_alive(pkt_keep_alive{0x12345678});
    ASSERT_TRUE(ka.has_value());
    EXPECT_EQ(ka->size(), 5U);
    const std::vector<std::uint8_t> ka_body(ka->begin() + 1, ka->end());
    EXPECT_EQ(decode_keep_alive(ka_body)->keep_alive_id, 0x12345678);

    const auto chat = encode_chat(pkt_chat{"hello world"});
    ASSERT_TRUE(chat.has_value());
    const std::vector<std::uint8_t> chat_body(chat->begin() + 1, chat->end());
    EXPECT_EQ(decode_chat(chat_body)->message, "hello world");

    const auto disc = encode_disconnect(pkt_disconnect{"Bye§1"});
    ASSERT_TRUE(disc.has_value());
    const std::vector<std::uint8_t> disc_body(disc->begin() + 1, disc->end());
    EXPECT_EQ(decode_disconnect(disc_body)->reason, "Bye§1");
}

TEST(Protocol29Test, MultiBlockChange0x34GoldenVector) {
    // chunk (1, -2), 1 record, 4 bytes: local_x=3, local_z=5, y=64, block_id=20 (glass), meta=7
    // packed = (3<<28)|(5<<24)|(64<<16)|(20<<4)|7 = 0x35400147
    const std::vector<std::uint8_t> body{
        0x00, 0x00, 0x00, 0x01,  // chunk_x = 1
        0xFF, 0xFF, 0xFF, 0xFE,  // chunk_z = -2
        0x00, 0x01,              // record_count = 1
        0x00, 0x00, 0x00, 0x04,  // data_size = 4
        0x35, 0x40, 0x01, 0x47   // packed record
    };
    const auto decoded = decode_multi_block_change(body);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->chunk_x, 1);
    EXPECT_EQ(decoded->chunk_z, -2);
    ASSERT_EQ(decoded->records.size(), 1U);
    EXPECT_EQ(decoded->records[0].local_x, 3U);
    EXPECT_EQ(decoded->records[0].local_z, 5U);
    EXPECT_EQ(decoded->records[0].y, 64U);
    EXPECT_EQ(decoded->records[0].block_id, 20U);
    EXPECT_EQ(decoded->records[0].metadata, 7U);
}

TEST(Protocol29Test, ServerListPingSingleByte) {
    const auto ping = encode_server_list_ping();
    ASSERT_EQ(ping.size(), 1U);
    EXPECT_EQ(ping[0], 0xFEU);
}

TEST(Protocol29Test, RejectsTruncatedFrames) {
    EXPECT_FALSE(decode_keep_alive({0x01U, 0x02U}).has_value());
    EXPECT_FALSE(decode_map_chunk({0x00U, 0x00U, 0x00U}).has_value());
    EXPECT_FALSE(decode_multi_block_change({0x00U, 0x01U}).has_value());
    EXPECT_FALSE(decode_block_change({0x00U}).has_value());
}


TEST(Protocol29Test, BlockPlacement0x0FGoldenVector) {
    mc125::protocol::pkt_player_block_placement empty{10, 64, -5, 1, -1, 0, 0};
    const auto e_bytes = mc125::protocol::encode_player_block_placement(empty);
    ASSERT_TRUE(e_bytes.has_value());
    ASSERT_EQ(e_bytes->size(), 13U);
    EXPECT_EQ((*e_bytes)[0], 0x0FU);
    EXPECT_EQ((*e_bytes)[5], 64U);
    EXPECT_EQ((*e_bytes)[10], 1U);
    EXPECT_EQ((*e_bytes)[11], 0xFFU);
    EXPECT_EQ((*e_bytes)[12], 0xFFU);

    mc125::protocol::pkt_player_block_placement item{10, 64, -5, 1, 4, 64, 0};
    const auto i_bytes = mc125::protocol::encode_player_block_placement(item);
    ASSERT_TRUE(i_bytes.has_value());
    ASSERT_EQ(i_bytes->size(), 16U);
    EXPECT_EQ((*i_bytes)[12], 4U);
    EXPECT_EQ((*i_bytes)[13], 64U);
}


TEST(Protocol29Test, DecodesSetSlot0x67) {
    const std::vector<std::uint8_t> body{0x00, 0x00, 0x24, 0x00, 0x04, 0x40, 0x00, 0x00};
    const auto s = mc125::protocol::decode_set_slot(body);
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(s->window_id, 0);
    EXPECT_EQ(s->slot, 36);
    EXPECT_EQ(s->item_id, 4);
    EXPECT_EQ(s->count, 64);
    EXPECT_EQ(s->damage, 0);
    const std::vector<std::uint8_t> empty_body{0x00, 0x00, 0x24, 0xFF, 0xFF};
    const auto e = mc125::protocol::decode_set_slot(empty_body);
    ASSERT_TRUE(e.has_value());
    EXPECT_EQ(e->item_id, -1);
}

TEST(Protocol29Test, DecodesSetWindowItems0x68) {
    // window_id=0, count=2, slot0=empty(-1), slot1=(id=4, count=16, damage=1)
    const std::vector<std::uint8_t> body{
        0x00, 0x00, 0x02,
        0xFF, 0xFF,
        0x00, 0x04, 0x10, 0x00, 0x01
    };
    const auto w = mc125::protocol::decode_set_window_items(body);
    ASSERT_TRUE(w.has_value());
    EXPECT_EQ(w->window_id, 0);
    ASSERT_EQ(w->items.size(), 2U);
    EXPECT_EQ(w->items[0].item_id, -1);
    EXPECT_EQ(w->items[1].item_id, 4);
    EXPECT_EQ(w->items[1].count, 16);
    EXPECT_EQ(w->items[1].damage, 1);
}

TEST(Protocol29Test, DecodesSetSlotWithOptionalNbtBlob) {
    // window_id=0, slot=36, item_id=276 (diamond sword), count=1, damage=5, nbt_len=3, bytes={0x1F,0x8B,0x08}
    const std::vector<std::uint8_t> with_nbt{
        0x00, 0x00, 0x24,
        0x01, 0x14, 0x01, 0x00, 0x05,
        0x00, 0x03, 0x1F, 0x8B, 0x08
    };
    const auto s = mc125::protocol::decode_set_slot(with_nbt);
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(s->item_id, 276);
    EXPECT_EQ(s->count, 1);
    EXPECT_EQ(s->damage, 5);
    ASSERT_EQ(s->nbt_data.size(), 3U);
    EXPECT_EQ(s->nbt_data[0], 0x1FU);
    // nbt_len=-1 means no NBT tag attached
    const std::vector<std::uint8_t> no_nbt{
        0x00, 0x00, 0x24,
        0x01, 0x14, 0x01, 0x00, 0x00,
        0xFF, 0xFF
    };
    const auto s2 = mc125::protocol::decode_set_slot(no_nbt);
    ASSERT_TRUE(s2.has_value());
    EXPECT_TRUE(s2->nbt_data.empty());
}

TEST(Protocol29Test, DecodesHealthAbilitiesAndStatePackets) {
    // 0x08: health=20, food=18, saturation=5.0f (0x40A00000)
    const std::vector<std::uint8_t> hp_body{0x00, 0x14, 0x00, 0x12, 0x40, 0xA0, 0x00, 0x00};
    const auto hp = mc125::protocol::decode_update_health(hp_body);
    ASSERT_TRUE(hp.has_value());
    EXPECT_EQ(hp->health, 20);
    EXPECT_EQ(hp->food, 18);
    EXPECT_FLOAT_EQ(hp->food_saturation, 5.0F);

    // 0x1D: entity_id=42
    const auto de = mc125::protocol::decode_destroy_entity({0x00, 0x00, 0x00, 0x2A});
    ASSERT_TRUE(de.has_value());
    EXPECT_EQ(de->entity_id, 42);

    // 0x46: reason=3 (change game mode), game_mode=1 (creative)
    const auto st = mc125::protocol::decode_new_invalid_state({0x03, 0x01});
    ASSERT_TRUE(st.has_value());
    EXPECT_EQ(st->reason, 3);
    EXPECT_EQ(st->game_mode, 1);

    // 0x65: window_id=0
    const auto cw = mc125::protocol::decode_close_window({0x00});
    ASSERT_TRUE(cw.has_value());
    EXPECT_EQ(cw->window_id, 0);

    // 0xCA: invulnerable=1, flying=0, allow_flying=1, instant_destroy=1
    const auto ab = mc125::protocol::decode_player_abilities({0x01, 0x00, 0x01, 0x01});
    ASSERT_TRUE(ab.has_value());
    EXPECT_TRUE(ab->invulnerable);
    EXPECT_FALSE(ab->flying);
    EXPECT_TRUE(ab->allow_flying);
    EXPECT_TRUE(ab->instant_destroy);
}

TEST(Protocol29Test, DecodesEntityMovementAndWindowPackets) {
    const auto vel = mc125::protocol::decode_entity_velocity(
        {0x00, 0x00, 0x00, 0x07, 0x00, 0x10, 0xFF, 0xF0, 0x00, 0x20});
    ASSERT_TRUE(vel.has_value());
    EXPECT_EQ(vel->entity_id, 7);
    EXPECT_EQ(vel->vx, 16);
    EXPECT_EQ(vel->vy, -16);
    EXPECT_EQ(vel->vz, 32);

    const auto rel = mc125::protocol::decode_entity_relative_move(
        {0x00, 0x00, 0x00, 0x09, 0x01, 0xFE, 0x03});
    ASSERT_TRUE(rel.has_value());
    EXPECT_EQ(rel->entity_id, 9);
    EXPECT_EQ(rel->dy, -2);

    const auto look = mc125::protocol::decode_entity_look(
        {0x00, 0x00, 0x00, 0x09, 0x40, 0x10});
    ASSERT_TRUE(look.has_value());
    EXPECT_EQ(look->yaw, 64);

    const auto lm = mc125::protocol::decode_entity_look_move(
        {0x00, 0x00, 0x00, 0x09, 0x01, 0x02, 0x03, 0x40, 0x10});
    ASSERT_TRUE(lm.has_value());
    EXPECT_EQ(lm->dz, 3);

    const auto tp = mc125::protocol::decode_entity_teleport(
        {0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x08, 0x00,
         0xFF, 0xFF, 0xFF, 0xE0, 0x20, 0x00});
    ASSERT_TRUE(tp.has_value());
    EXPECT_EQ(tp->x, 32);
    EXPECT_EQ(tp->z, -32);

    const auto bar = mc125::protocol::decode_update_progress_bar(
        {0x01, 0x00, 0x00, 0x00, 0xC8});
    ASSERT_TRUE(bar.has_value());
    EXPECT_EQ(bar->value, 200);
}

TEST(Protocol29Test, DecodesEntitySpawnsAndSkipsMetadata) {
    // 0x15: pickup spawn (eid=5, item_id=4, count=1, dmg=0, x=32, y=64, z=-32, yaw=1, pitch=2, roll=3)
    const auto p = mc125::protocol::decode_pickup_spawn({
        0x00, 0x00, 0x00, 0x05,
        0x00, 0x04, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x20,
        0x00, 0x00, 0x00, 0x40,
        0xFF, 0xFF, 0xFF, 0xE0,
        0x01, 0x02, 0x03
    });
    ASSERT_TRUE(p.has_value());
    EXPECT_EQ(p->entity_id, 5);
    EXPECT_EQ(p->item_id, 4);
    EXPECT_EQ(p->z, -32);
    EXPECT_EQ(p->roll, 3);

    // Metadata: type 0 (byte, idx 0, val 0), type 1 (short, idx 1, val 300), terminator 0x7F
    const std::vector<std::uint8_t> meta{
        0x00, 0x00,
        0x21, 0x01, 0x2C,
        0x7F
    };
    EXPECT_TRUE(mc125::protocol::skip_entity_metadata_bytes(meta, 0U));
    EXPECT_FALSE(mc125::protocol::skip_entity_metadata_bytes({0x00, 0x00}, 0U));
}


TEST(Protocol29Test, EncodesWindowClick0x66) {
    pkt_window_click p;
    p.window_id = 1;
    p.slot = 36;
    p.right_click = 0;
    p.action_number = 7;
    p.shift = true;
    p.item_id = 1;
    p.item_count = 16;
    p.item_damage = 0;
    const auto bytes = encode_window_click(p);
    ASSERT_TRUE(bytes.has_value());
    EXPECT_EQ((*bytes)[0], 0x66U);
    EXPECT_EQ((*bytes)[1], 0x01U);  // window_id
    EXPECT_EQ((*bytes)[3], 36U);    // slot lo
    EXPECT_EQ((*bytes)[7], 1U);     // shift=true
}

}  // namespace

TEST(Protocol29Test, CoversAll68VanillaPacketIds) {
    constexpr packet_id all_ids[] = {
        packet_id::keep_alive, packet_id::login, packet_id::handshake, packet_id::chat,
        packet_id::time_update, packet_id::entity_equipment, packet_id::spawn_position,
        packet_id::use_entity, packet_id::update_health, packet_id::respawn,
        packet_id::player_grounded, packet_id::player_position, packet_id::player_look,
        packet_id::player_position_look, packet_id::player_digging, packet_id::player_block_placement,
        packet_id::held_item_change, packet_id::use_bed, packet_id::animation,
        packet_id::entity_action, packet_id::named_entity_spawn, packet_id::pickup_spawn,
        packet_id::collect_item, packet_id::spawn_object, packet_id::mob_spawn,
        packet_id::spawn_painting, packet_id::spawn_exp_orb, packet_id::entity_velocity,
        packet_id::destroy_entity, packet_id::entity, packet_id::entity_relative_move,
        packet_id::entity_look, packet_id::entity_look_move, packet_id::entity_teleport,
        packet_id::entity_head_look, packet_id::entity_status, packet_id::attach_entity,
        packet_id::entity_metadata, packet_id::entity_effect, packet_id::remove_entity_effect,
        packet_id::set_experience, packet_id::pre_chunk, packet_id::map_chunk,
        packet_id::multi_block_change, packet_id::block_change, packet_id::block_action,
        packet_id::explosion, packet_id::sound_effect, packet_id::new_invalid_state,
        packet_id::thunderbolt, packet_id::open_window, packet_id::close_window,
        packet_id::window_click, packet_id::set_slot, packet_id::set_window_items,
        packet_id::update_progress_bar, packet_id::confirm_transaction,
        packet_id::creative_inventory_action, packet_id::enchant_item, packet_id::update_sign,
        packet_id::item_data, packet_id::update_tile_entity, packet_id::increment_statistic,
        packet_id::player_list_item, packet_id::player_abilities, packet_id::plugin_message,
        packet_id::server_list_ping, packet_id::disconnect
    };
    EXPECT_EQ(sizeof(all_ids) / sizeof(all_ids[0]), 68U);
    EXPECT_EQ(static_cast<std::uint8_t>(packet_id::player_list_item), 0xC9U);
    EXPECT_EQ(static_cast<std::uint8_t>(packet_id::use_entity), 0x07U);
    EXPECT_EQ(static_cast<std::uint8_t>(packet_id::enchant_item), 0x6CU);
}

TEST(Protocol29Test, EncodesAndDecodesAllV2Codecs) {
    // 0x07 use_entity
    const auto ue = encode_use_entity(pkt_use_entity{10, 20, true});
    ASSERT_TRUE(ue.has_value());
    EXPECT_EQ((*ue)[0], 0x07U);
    const auto ue_dec = decode_use_entity({ue->begin() + 1, ue->end()});
    ASSERT_TRUE(ue_dec.has_value());
    EXPECT_EQ(ue_dec->user_id, 10);
    EXPECT_EQ(ue_dec->target_id, 20);
    EXPECT_TRUE(ue_dec->left_click);

    // 0x11 use_bed
    const auto bed = decode_use_bed({0, 0, 0, 5, 0, 0, 0, 0, 1, 64, 0, 0, 0, 2});
    ASSERT_TRUE(bed.has_value());
    EXPECT_EQ(bed->entity_id, 5);
    EXPECT_EQ(bed->y, 64);

    // 0x13 entity_action
    const auto ea = encode_entity_action(pkt_entity_action{7, 1});
    ASSERT_TRUE(ea.has_value());
    EXPECT_EQ((*ea)[0], 0x13U);
    const auto ea_dec = decode_entity_action({ea->begin() + 1, ea->end()});
    ASSERT_TRUE(ea_dec.has_value());
    EXPECT_EQ(ea_dec->action, 1);

    // 0x16 collect_item
    const auto ci = decode_collect_item({0, 0, 0, 9, 0, 0, 0, 3});
    ASSERT_TRUE(ci.has_value());
    EXPECT_EQ(ci->collected_id, 9);
    EXPECT_EQ(ci->collector_id, 3);

    // 0x17 spawn_object (with thrower velocity)
    const auto so = decode_spawn_object({
        0, 0, 0, 11, 60,
        0, 0, 0, 32, 0, 0, 0, 64, 0, 0, 0, 96,
        0, 0, 0, 1,
        0, 10, 0, 20, 0, 30
    });
    ASSERT_TRUE(so.has_value());
    EXPECT_EQ(so->type, 60);
    EXPECT_EQ(so->vx, 10);
    EXPECT_EQ(so->vz, 30);

    // 0x19 spawn_painting ("Hi")
    const auto sp = decode_spawn_painting({
        0, 0, 0, 12,
        0, 2, 0, 'H', 0, 'i',
        0, 0, 0, 1, 0, 0, 0, 64, 0, 0, 0, 2, 0, 0, 0, 3
    });
    ASSERT_TRUE(sp.has_value());
    EXPECT_EQ(sp->title, "Hi");
    EXPECT_EQ(sp->direction, 3);

    // 0x1A spawn_exp_orb
    const auto orb = decode_spawn_exp_orb({
        0, 0, 0, 13, 0, 0, 0, 10, 0, 0, 0, 20, 0, 0, 0, 30, 0, 7
    });
    ASSERT_TRUE(orb.has_value());
    EXPECT_EQ(orb->count, 7);

    // 0x1E entity, 0x23 head_look, 0x26 status, 0x27 attach
    EXPECT_EQ(decode_entity({0, 0, 0, 4})->entity_id, 4);
    EXPECT_EQ(decode_entity_head_look({0, 0, 0, 4, 64})->head_yaw, 64);
    EXPECT_EQ(decode_entity_status({0, 0, 0, 4, 2})->status, 2);
    EXPECT_EQ(decode_attach_entity({0, 0, 0, 4, 0, 0, 0, 9})->vehicle_id, 9);

    // 0x29 entity_effect, 0x2A remove_entity_effect
    const auto ef = decode_entity_effect({0, 0, 0, 4, 1, 0, 0, 200});
    ASSERT_TRUE(ef.has_value());
    EXPECT_EQ(ef->duration, 200);
    EXPECT_EQ(decode_remove_entity_effect({0, 0, 0, 4, 1})->effect_id, 1);

    // 0x2B set_experience (0.5F, level=3, total=42)
    const auto xp = decode_set_experience({0x3F, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x2A});
    ASSERT_TRUE(xp.has_value());
    EXPECT_FLOAT_EQ(xp->bar, 0.5F);
    EXPECT_EQ(xp->level, 3);
    EXPECT_EQ(xp->total, 42);

    // 0x36 block_action
    const auto ba = decode_block_action({0, 0, 0, 1, 0, 64, 0, 0, 0, 2, 1, 5});
    ASSERT_TRUE(ba.has_value());
    EXPECT_EQ(ba->byte2, 5);

    // 0x3C explosion (1 offset)
    const auto ex = decode_explosion({
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0x40, 0x80, 0x00, 0x00,
        0, 0, 0, 1,
        1, 2, 3
    });
    ASSERT_TRUE(ex.has_value());
    EXPECT_FLOAT_EQ(ex->radius, 4.0F);
    ASSERT_EQ(ex->records.size(), 1U);
    EXPECT_EQ(ex->records[0].dy, 2);

    // 0x3D sound_effect, 0x47 thunderbolt
    EXPECT_EQ(decode_sound_effect({0, 0, 0x03, 0xE8, 0, 0, 0, 1, 64, 0, 0, 0, 2, 0, 0, 0, 0})->effect_id, 1000);
    EXPECT_EQ(decode_thunderbolt({0, 0, 0, 99, 1, 0, 0, 0, 1, 0, 0, 0, 64, 0, 0, 0, 2})->entity_id, 99);

    // 0x6A confirm_transaction
    const auto ct = encode_confirm_transaction(pkt_confirm_transaction{1, 12, true});
    ASSERT_TRUE(ct.has_value());
    EXPECT_EQ((*ct)[0], 0x6AU);
    const auto ct_dec = decode_confirm_transaction({ct->begin() + 1, ct->end()});
    ASSERT_TRUE(ct_dec.has_value());
    EXPECT_TRUE(ct_dec->accepted);

    // 0x6B creative_inventory_action
    const auto cia = encode_creative_inventory_action(
        pkt_creative_inventory_action{36, slot_item{1, 64, 0, {}}});
    ASSERT_TRUE(cia.has_value());
    EXPECT_EQ((*cia)[0], 0x6BU);
    const auto cia_dec = decode_creative_inventory_action({cia->begin() + 1, cia->end()});
    ASSERT_TRUE(cia_dec.has_value());
    EXPECT_EQ(cia_dec->slot, 36);
    EXPECT_EQ(cia_dec->item.item_id, 1);

    // 0x6C enchant_item
    const auto ei = encode_enchant_item(pkt_enchant_item{2, 1});
    ASSERT_TRUE(ei.has_value());
    EXPECT_EQ((*ei)[0], 0x6CU);
    const auto ei_dec = decode_enchant_item({ei->begin() + 1, ei->end()});
    ASSERT_TRUE(ei_dec.has_value());
    EXPECT_EQ(ei_dec->enchantment, 1);

    // 0x83 item_data, 0x84 update_tile_entity, 0xC8 increment_statistic
    const auto id = decode_item_data({0x01, 0x66, 0x00, 0x03, 0x02, 0xAA, 0xBB});
    ASSERT_TRUE(id.has_value());
    EXPECT_EQ(id->data.size(), 2U);
    const auto ute = decode_update_tile_entity({
        0, 0, 0, 1, 0, 64, 0, 0, 0, 2, 1,
        0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0, 0
    });
    ASSERT_TRUE(ute.has_value());
    EXPECT_EQ(ute->custom1, 50);
    const auto st = decode_increment_statistic({0, 0, 0x03, 0xE8, 5});
    ASSERT_TRUE(st.has_value());
    EXPECT_EQ(st->amount, 5);
}

TEST(Protocol29Test, BlockPlacement0x0FIncludesNbtMarkerForDamageableItems) {
    const auto sword = encode_player_block_placement(
        pkt_player_block_placement{1, 64, 2, 1, 276, 1, 0});
    ASSERT_TRUE(sword.has_value());
    ASSERT_EQ(sword->size(), 18U);
    EXPECT_EQ((*sword)[16], 0xFFU);
    EXPECT_EQ((*sword)[17], 0xFFU);

    const auto stone = encode_player_block_placement(
        pkt_player_block_placement{1, 64, 2, 1, 1, 1, 0});
    ASSERT_TRUE(stone.has_value());
    EXPECT_EQ(stone->size(), 16U);
}
