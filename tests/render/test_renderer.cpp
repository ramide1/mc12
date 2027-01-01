#include "mc125/render/frustum.h"
#include "mc125/render/render_backend.h"
#include "mc125/render/vulkan_backend.h"
#include "mc125/render/renderer.h"

#include <gtest/gtest.h>

#include <vector>

namespace {

using namespace mc125::render;

TEST(RendererTest, SelectsCorrectBackendAcrossAllOpenGlVersions) {
    EXPECT_EQ(select_gl_backend(0, 9), gl_backend::none);
    EXPECT_EQ(select_gl_backend(1, 0), gl_backend::gl_1x_fixed);
    EXPECT_EQ(select_gl_backend(1, 5), gl_backend::gl_1x_fixed);
    EXPECT_EQ(select_gl_backend(2, 0), gl_backend::gl_2x_compat);
    EXPECT_EQ(select_gl_backend(2, 1), gl_backend::gl_2x_compat);
    EXPECT_EQ(select_gl_backend(2, 2), gl_backend::gl_2x_compat);
    EXPECT_EQ(select_gl_backend(3, 0), gl_backend::gl_3x_4x_core);
    EXPECT_EQ(select_gl_backend(3, 3), gl_backend::gl_3x_4x_core);
    EXPECT_EQ(select_gl_backend(4, 6), gl_backend::gl_3x_4x_core);
}

TEST(RendererTest, PerspectiveAndViewMatricesAreValid) {
    const auto proj = make_perspective(70.0F, 16.0F / 9.0F, 0.05F, 256.0F);
    EXPECT_GT(proj[0], 0.0F);
    EXPECT_GT(proj[5], 0.0F);
    EXPECT_FLOAT_EQ(proj[11], -1.0F);

    const camera cam{10.0F, 64.0F, -5.0F, 0.0F, 0.0F, 70.0F, 0.05F, 256.0F};
    const auto view = make_view_matrix(cam);
    EXPECT_FLOAT_EQ(view[12], -10.0F);
    EXPECT_FLOAT_EQ(view[13], -64.0F);
    EXPECT_FLOAT_EQ(view[14], 5.0F);
}

TEST(RendererTest, GeneratesVersionMatchedCoreShaders) {
    const auto s30 = make_core_shader_source(3, 0);
    EXPECT_NE(s30.vertex.find("#version 130"), std::string::npos);
    EXPECT_NE(s30.fragment.find("#version 130"), std::string::npos);

    const auto s31 = make_core_shader_source(3, 1);
    EXPECT_NE(s31.vertex.find("#version 140"), std::string::npos);

    const auto s32 = make_core_shader_source(3, 2);
    EXPECT_NE(s32.vertex.find("#version 150 core"), std::string::npos);

    const auto s33 = make_core_shader_source(3, 3);
    EXPECT_NE(s33.vertex.find("#version 330 core"), std::string::npos);
    EXPECT_NE(s33.vertex.find("u_mvp"), std::string::npos);
    EXPECT_NE(s33.fragment.find("u_tex"), std::string::npos);
    EXPECT_NE(s33.fragment.find("u_has_tex"), std::string::npos);

    const auto s46 = make_core_shader_source(4, 6);
    EXPECT_NE(s46.vertex.find("#version 330 core"), std::string::npos);

    const auto gles3 = make_core_shader_source(3, 0, true);
    EXPECT_NE(gles3.vertex.find("#version 300 es"), std::string::npos);
    EXPECT_NE(gles3.vertex.find("precision highp float;"), std::string::npos);
    EXPECT_NE(gles3.fragment.find("#version 300 es"), std::string::npos);
    EXPECT_NE(gles3.fragment.find("precision mediump float;"), std::string::npos);
}

TEST(RendererTest, RenderFrameCountsIndexedVerticesHeadlessly) {
    renderer r;
    ASSERT_TRUE(r.init(1, 0));
    EXPECT_EQ(r.active_backend(), gl_backend::gl_1x_fixed);

    chunk_mesh mesh;
    mesh.vertices.resize(4);
    mesh.indices = {0, 1, 2, 0, 2, 3};
    r.render_frame(1280, 720, camera{}, {mesh});
    EXPECT_EQ(r.last_draw_vertices(), 6U);

    ASSERT_TRUE(r.init(3, 3));
    EXPECT_EQ(r.active_backend(), gl_backend::gl_3x_4x_core);
    r.render_frame(1280, 720, camera{}, {mesh});
    EXPECT_EQ(r.last_draw_vertices(), 6U);
}

TEST(RendererTest, BuildsHudOverlayWithCrosshairAndHotbar) {
    hud_state hud;
    hud.selected_slot = 2;
    hud.slot_occupied[0] = true;
    hud.slot_item_id[0] = 4;
    hud.slot_occupied[2] = true;
    hud.slot_item_id[2] = 89;

    const chunk_mesh m = build_hud_mesh(1280, 720, hud);
    // Quads: 2 crosshair + 1 bar bg + 20 health/food segments + 9 slot bg + 1 selected border + 2 occupied icons = 35 quads
    EXPECT_EQ(m.vertices.size(), 35U * 4U);
    EXPECT_EQ(m.indices.size(), 35U * 6U);
    for (const auto& v : m.vertices) {
        EXPECT_GE(v.x, -1.0F);
        EXPECT_LE(v.x, 1.0F);
        EXPECT_GE(v.y, -1.0F);
        EXPECT_LE(v.y, 1.0F);
    }

    renderer r;
    ASSERT_TRUE(r.init(3, 3));
    r.render_hud(1280, 720, hud);
    EXPECT_EQ(r.last_hud_vertices(), 35U * 6U);
    // Verify shade was properly stored in shade field (not block_light)
    EXPECT_EQ(m.vertices[0].shade, 245U);
    const chunk_mesh icons = build_hud_icon_mesh(1280, 720, hud);
    EXPECT_EQ(icons.vertices.size(), 2U * 4U);
    EXPECT_EQ(icons.indices.size(), 2U * 6U);

    hud_state hud_cnt = hud;
    hud_cnt.slot_count[0] = 64;
    const chunk_mesh m_cnt = build_hud_mesh(1280, 720, hud_cnt);
    EXPECT_GT(m_cnt.indices.size(), m.indices.size());
}

TEST(RendererTest, SkyColorFollowsDayNightCycle) {
    const sky_color noon = compute_sky_color(6000);
    const sky_color midnight = compute_sky_color(18000);
    EXPECT_GT(noon.b, midnight.b);
    EXPECT_GT(noon.r, midnight.r);
    EXPECT_GE(midnight.b, 0.0F);
}

TEST(RendererTest, BuildsEntityBoundingBoxMesh) {
    mc125::world::entity_tracker tracker;
    mc125::world::tracked_entity e1;
    e1.entity_id = 1;
    e1.kind = mc125::world::entity_kind::player;
    e1.raw_x = 0; e1.raw_y = 2048; e1.raw_z = 0;
    tracker.upsert(e1);
    mc125::world::tracked_entity e2;
    e2.entity_id = 2;
    e2.kind = mc125::world::entity_kind::pickup;
    e2.raw_x = 64; e2.raw_y = 2048; e2.raw_z = 32;
    tracker.upsert(e2);

    const chunk_mesh m = build_entity_mesh(tracker);
    // 2 entities * 6 faces = 12 quads
    EXPECT_EQ(m.vertices.size(), 12U * 4U);
    EXPECT_EQ(m.indices.size(), 12U * 6U);
}


TEST(RendererTest, BuildsCraftingAndFurnaceStationOverlays) {
    hud_state base;
    const chunk_mesh m_base = build_hud_mesh(1280, 720, base);

    hud_state craft3 = base;
    craft3.station_open = true;
    craft3.station_grid_size = 3;
    const chunk_mesh m_craft3 = build_hud_mesh(1280, 720, craft3);
    // panel + 9 grid slots + 1 output slot = 11 extra quads
    EXPECT_EQ(m_craft3.indices.size(), m_base.indices.size() + 11U * 6U);

    hud_state furnace_hud = base;
    furnace_hud.station_open = true;
    furnace_hud.station_grid_size = 4;
    furnace_hud.furnace_burning = true;
    furnace_hud.furnace_progress = 0.5F;
    const chunk_mesh m_furn = build_hud_mesh(1280, 720, furnace_hud);
    // panel + input + fuel + output + bar bg + bar fill = 6 extra quads
    EXPECT_EQ(m_furn.indices.size(), m_base.indices.size() + 6U * 6U);
}


TEST(RendererTest, CelestialAngleAndChestOverlay) {
    EXPECT_NEAR(compute_celestial_angle(6000), 0.0F, 0.01F);
    EXPECT_NEAR(compute_celestial_angle(18000), 0.5F, 0.01F);

    hud_state base;
    const chunk_mesh m_base = build_hud_mesh(1280, 720, base);
    hud_state chest = base;
    chest.station_open = true;
    chest.station_grid_size = 5;
    const chunk_mesh m_chest = build_hud_mesh(1280, 720, chest);
    // panel + 27 slots = 28 extra quads
    EXPECT_EQ(m_chest.indices.size(), m_base.indices.size() + 28U * 6U);
}


TEST(RendererTest, BuildsSunAndMoonCelestialMesh) {
    const chunk_mesh noon = build_sky_celestial_mesh(6000);
    const chunk_mesh midnight = build_sky_celestial_mesh(18000);
    ASSERT_EQ(noon.vertices.size(), 8U);
    ASSERT_EQ(noon.indices.size(), 12U);
    // Sun (vertex 0) is above horizon at noon and below at midnight.
    EXPECT_GT(noon.vertices[0].y, 0.0F);
    EXPECT_LT(midnight.vertices[0].y, 0.0F);
}


TEST(RendererTest, BuildsCloudsAndNightStarsMeshes) {
    const chunk_mesh clouds0 = build_clouds_mesh(0);
    const chunk_mesh clouds1 = build_clouds_mesh(1000);
    ASSERT_FALSE(clouds0.indices.empty());
    EXPECT_GT(clouds1.vertices[0].x, clouds0.vertices[0].x);

    const chunk_mesh day_stars = build_stars_mesh(6000);
    const chunk_mesh night_stars = build_stars_mesh(18000);
    EXPECT_TRUE(day_stars.indices.empty());
    EXPECT_FALSE(night_stars.indices.empty());
}


TEST(RendererTest, BuildsParticleAndProjectileMeshes) {
    mc125::world::particle_manager pm;
    pm.spawn_block_burst(1.0, 2.0, 3.0, 4U);
    const chunk_mesh p_mesh = build_particle_mesh(pm);
    EXPECT_EQ(p_mesh.indices.size(), 4U * 6U);

    mc125::world::projectile_manager arrows;
    (void)arrows.spawn_arrow(0.0, 4.0, 0.0, 1.0, 0.0, 0.0);
    const chunk_mesh a_mesh = build_projectile_mesh(arrows);
    EXPECT_EQ(a_mesh.indices.size(), 6U);
}

}  // namespace

TEST(RendererTest, FrustumCullsBehindAndOutsideAabbs) {
    using namespace mc125::render;
    camera cam{};
    cam.x = 0.0F;
    cam.y = 0.0F;
    cam.z = 0.0F;
    cam.yaw_deg = 0.0F;
    cam.pitch_deg = 0.0F;
    cam.fov_deg = 70.0F;
    cam.near_plane = 0.1F;
    cam.far_plane = 100.0F;

    const mat4 vp = multiply_mat4(make_perspective(cam.fov_deg, 16.0F / 9.0F, cam.near_plane, cam.far_plane),
                                  make_view_matrix(cam));
    const view_frustum f = extract_frustum(vp);

    EXPECT_TRUE(is_aabb_visible(f, -1.0F, -1.0F, -10.0F, 1.0F, 1.0F, -8.0F));    // in front
    EXPECT_FALSE(is_aabb_visible(f, -1.0F, -1.0F, 5.0F, 1.0F, 1.0F, 7.0F));      // behind camera
    EXPECT_FALSE(is_aabb_visible(f, 50.0F, -1.0F, -10.0F, 52.0F, 1.0F, -8.0F));  // far right
    EXPECT_FALSE(is_aabb_visible(f, -1.0F, -1.0F, -150.0F, 1.0F, 1.0F, -140.0F)); // beyond far plane
}

TEST(RendererTest, SelectsGraphicsApiWithVulkanFallback) {
    using namespace mc125::render;
    EXPECT_EQ(parse_requested_renderer("opengl"), requested_renderer::opengl);
    EXPECT_EQ(parse_requested_renderer("vulkan"), requested_renderer::vulkan);
    EXPECT_EQ(parse_requested_renderer("auto"), requested_renderer::auto_select);
    EXPECT_FALSE(parse_requested_renderer("directx").has_value());

    EXPECT_EQ(select_graphics_api(requested_renderer::opengl, true, true), graphics_api::opengl);
    EXPECT_EQ(select_graphics_api(requested_renderer::vulkan, false, false), graphics_api::opengl);
    EXPECT_EQ(select_graphics_api(requested_renderer::vulkan, true, false), graphics_api::opengl);
    EXPECT_EQ(select_graphics_api(requested_renderer::vulkan, true, true), graphics_api::vulkan);
    EXPECT_EQ(select_graphics_api(requested_renderer::auto_select, true, true), graphics_api::vulkan);
    EXPECT_EQ(select_graphics_api(requested_renderer::auto_select, false, true), graphics_api::opengl);

    auto backend = create_render_backend(graphics_api::opengl);
    ASSERT_NE(backend, nullptr);
    EXPECT_TRUE(backend->init(3, 3));
    backend->shutdown();
}

TEST(RendererTest, RenderOverlayCountsVerticesHeadlessly) {
    renderer r;
    ASSERT_TRUE(r.init(3, 3));
    r.render_hud(854, 480, hud_state{});
    const std::size_t base = r.last_hud_vertices();
    chunk_mesh ov;
    ov.vertices.resize(4);
    ov.indices = {0, 1, 2, 0, 2, 3};
    r.render_overlay(854, 480, ov);
    EXPECT_EQ(r.last_hud_vertices(), base + 6U);
}

TEST(RendererTest, VulkanBackendProbesWithoutCrash) {
    mc125::render::vulkan_render_backend vk;
    EXPECT_EQ(vk.api(), mc125::render::graphics_api::vulkan);
    const bool probed = mc125::render::vulkan_render_backend::probe_support();
#ifndef MC125_HAVE_VULKAN
    EXPECT_FALSE(probed);
    EXPECT_FALSE(vk.init(1, 2));
#else
    (void)probed;
#endif
    vk.shutdown();
    EXPECT_EQ(vk.last_draw_vertices(), 0U);
}

TEST(RendererTest, CreateRenderBackendMatchesCompileFlags) {
    auto gl_backend_ptr = mc125::render::create_render_backend(mc125::render::graphics_api::opengl);
    ASSERT_NE(gl_backend_ptr, nullptr);
    EXPECT_NE(gl_backend_ptr->api(), mc125::render::graphics_api::vulkan);

    auto vk_backend_ptr = mc125::render::create_render_backend(mc125::render::graphics_api::vulkan);
    ASSERT_NE(vk_backend_ptr, nullptr);
#ifdef MC125_HAVE_VULKAN
    EXPECT_EQ(vk_backend_ptr->api(), mc125::render::graphics_api::vulkan);
#else
    EXPECT_NE(vk_backend_ptr->api(), mc125::render::graphics_api::vulkan);
#endif
}

TEST(RendererTest, BuildsDynamic16x16LightmapWithWarmBlockAndCoolNightSky) {
    const auto noon_sky = mc125::render::sample_lightmap_rgb(0U, 15U, 6000);
    const auto night_sky = mc125::render::sample_lightmap_rgb(0U, 15U, 18000);
    EXPECT_GT(noon_sky.r, night_sky.r);
    EXPECT_GT(night_sky.b, night_sky.r);  // cool moonlight tint

    const auto torch_dark = mc125::render::sample_lightmap_rgb(15U, 0U, 18000);
    EXPECT_GT(torch_dark.r, torch_dark.b);  // warm torchlight tint

    mc125::render::renderer r;
    EXPECT_TRUE(r.init(3, 3));
    EXPECT_TRUE(r.update_lightmap_texture(6000, 0.0F));
    EXPECT_TRUE(r.has_lightmap_texture());
}

TEST(RendererTest, ComputesFogParamsAndProceduralTextureFx) {
    const mc125::render::sky_color sky{0.5F, 0.7F, 1.0F};
    const auto air_fog = mc125::render::compute_fog_params(sky, 96.0F, false, false);
    EXPECT_FLOAT_EQ(air_fog.end, 96.0F);
    EXPECT_FLOAT_EQ(air_fog.start, 72.0F);

    const auto water_fog = mc125::render::compute_fog_params(sky, 96.0F, true, false);
    EXPECT_GT(water_fog.b, water_fog.r);

    const auto lava_fog = mc125::render::compute_fog_params(sky, 96.0F, false, true);
    EXPECT_GT(lava_fog.r, lava_fog.b);

    const auto t0 = mc125::render::compute_texture_fx_tile(mc125::render::texture_fx_kind::water_still, 0U);
    const auto t5 = mc125::render::compute_texture_fx_tile(mc125::render::texture_fx_kind::water_still, 5U);
    EXPECT_NE(t0, t5);

    mc125::assets::image_rgba8 atlas;
    atlas.width = 256U;
    atlas.height = 256U;
    atlas.pixels.assign(256U * 256U * 4U, 0U);
    mc125::render::patch_terrain_atlas_fx(atlas, 3U);
    // Water tile 205 alpha at (x=13*16, y=12*16) should be non-zero.
    const std::size_t px = static_cast<std::size_t>(((12U * 16U) * 256U + (13U * 16U)) * 4U);
    EXPECT_GT(atlas.pixels[px + 3U], 0U);
}

TEST(RendererTest, BuildsRainAndSnowWeatherMeshes) {
    const auto dry = mc125::render::build_weather_mesh(0.0F, 64.0F, 0.0F, 100, 0.0F, false);
    EXPECT_TRUE(dry.indices.empty());

    const auto rain = mc125::render::build_weather_mesh(0.0F, 64.0F, 0.0F, 100, 1.0F, false);
    EXPECT_EQ(rain.quad_count(), 120U);
    EXPECT_GT(rain.vertices[0].b, rain.vertices[0].r);

    const auto snow = mc125::render::build_weather_mesh(0.0F, 64.0F, 0.0F, 100, 1.0F, true);
    EXPECT_EQ(snow.quad_count(), 120U);
    EXPECT_GE(snow.vertices[0].r, 240U);
}

TEST(RendererTest, DrawsInventoryMainArmorAndCursorItemIcons) {
    mc125::render::hud_state hud;
    hud.station_open = true;
    hud.station_grid_size = 2U;
    hud.main_item_id[0] = 1;    // stone
    hud.armor_item_id[1] = 20;  // block ID sample for icon quad test
    hud.cursor_item_id = 4;     // cobblestone
    hud.cursor_x = 320.0F;
    hud.cursor_y = 240.0F;

    const auto mesh = mc125::render::build_hud_icon_mesh(800, 600, hud);
    EXPECT_EQ(mesh.quad_count(), 3U);
}

TEST(RendererTest, BuildsExtruded3DCloudsMesh) {
    const auto clouds_t0 = mc125::render::build_clouds_mesh(0);
    const auto clouds_t1 = mc125::render::build_clouds_mesh(100);
    // 5x5 grid with ((gx*3 + gz*5) & 1) == 0 -> 13 cells * 6 faces = 78 quads
    EXPECT_EQ(clouds_t0.quad_count(), 78U);
    EXPECT_EQ(clouds_t1.quad_count(), 78U);
    EXPECT_GT(clouds_t1.vertices[0].x, clouds_t0.vertices[0].x);
    EXPECT_EQ(clouds_t0.vertices[0].shade, 255U);
}

TEST(RendererTest, BuildsLunarPhasesAndSignTextMeshes) {
    const auto day0 = mc125::render::build_sky_celestial_mesh(0);
    const auto day2 = mc125::render::build_sky_celestial_mesh(24000LL * 2LL);
    ASSERT_EQ(day0.quad_count(), 2U);
    ASSERT_EQ(day2.quad_count(), 2U);
    // Moon is the second quad (vertex 4..7): phase 0 -> u=0.0, phase 2 -> u=0.5
    EXPECT_FLOAT_EQ(day0.vertices[4].u, 0.0F);
    EXPECT_FLOAT_EQ(day2.vertices[4].u, 0.5F);

    const std::array<std::string, 4> lines{{"HI", "", "MC", ""}};
    const auto sign = mc125::render::build_sign_text_mesh(10.0F, 64.0F, 20.0F, 3U, true, lines);
    EXPECT_GT(sign.quad_count(), 0U);
    EXPECT_EQ(sign.indices.size() % 6U, 0U);
}
