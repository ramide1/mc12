# mc12

Clean-room C++17 implementation of **vanilla Minecraft 1.2.5** (MCP 6.2, network protocol version 29, Anvil region format 19133).

- **Client + functional Singleplayer** (no dedicated server, no Forge/FML, no jar mods).
- Binary-compatible with external vanilla Minecraft 1.2.5 servers.
- **Multi-backend renderer**: OpenGL 1.0–4.x (default), GL ES 3.00 (`-DMC125_USE_GLES=ON`), and optional **Vulkan 1.2+** (`-DMC125_ENABLE_VULKAN=ON` with `glslangValidator` SPIR-V shaders, swapchain, depth buffer, `terrain.png` descriptor set, command/geometry buffers, and GLFW `VkSurfaceKHR` helper).
- **Graphics / windowing / input**: **GLFW** (default, `-DMC125_ENABLE_GLFW=ON`) and optional **SDL2** KMSDRM/EGL + GameController backend (`-DMC125_ENABLE_SDL2=ON`) for R36S / PortMaster handhelds.
- **Gamepad / controller compatibility only**: **SDL3** (`-DMC125_ENABLE_SDL3_GAMEPAD=ON`).
- **Audio backends**: `null` (default headless) and optional **OpenAL** (`-DMC125_ENABLE_OPENAL=ON`) + **libvorbisfile** OGG decoder (`-DMC125_ENABLE_VORBIS=ON`).
- **Portable offline launch**: running `mc125_client` with no arguments starts on the title screen in offline mode, reading `username.txt` (default `Steve`), `options.txt`, `server.txt`/`servers.dat`, `saves/world`, and `assets.zip` (or `minecraft.jar`) from the current directory.
- CI matrix (`.github/workflows/ci.yml`, `actions/checkout@v7`, `actions/upload-artifact@v7`, `ccache`): **Linux x64/arm64**, **Windows x64 (`UCRT64`) / arm64 (`CLANGARM64`)**, and **R36S / PortMaster (arm64, GLES 3.0 + SDL2)**.

## Implemented Modules (161/161 tests passing)

- **`mc125_core_io`**: big-endian binary reader/writer, Modified UTF-8 (`0xC0 0x80` null), Java UTF-16BE with surrogate pairs.
- **`mc125_java_rng`**: exact 48-bit `java.util.Random` LCG (`0x5DEECE66DULL`, `0xBULL`).
- **`mc125_registries`**: vanilla MC 1.2.5 block registry (IDs 0–122: name, solid, opaque, light opacity/emission, render shape).
- **`mc125_assets`**: clean-room ZIP reader (Stored `0` / Deflate `8` + CRC32), clean-room PNG decoder (8-bit non-interlaced, color types `0/2/3/4/6`, `PLTE` + `tRNS`, scanline filters `0..4`, `zlib`), and `texture_loader` (`load_terrain_atlas`, `load_font_atlas`, `load_gui_atlas`, `load_icons_atlas`, `load_dirt_background`, `load_inventory_gui`, `load_title_logo`).
- **`mc125_nbt`**: NBT tags `0–11` (including `TAG_Int_Array`) with gzip/zlib compression.
- **`mc125_storage_anvil`**: `.mca` 32×32 chunk region reader/writer (2×4 KiB header sectors, timestamps, zlib/gzip).
- **`mc125_protocol_29`**: binary codecs and safe `client_session` handlers for all `68/68` vanilla packet IDs (`0x00`, `0x01`, `0x02`, `0x03`, `0x04`, `0x05`, `0x06`, `0x08`, `0x09`, `0x0A`, `0x0B`, `0x0C`, `0x0D`, `0x0E`, `0x0F`, `0x10`, `0x12`, `0x14`, `0x15`, `0x18`, `0x1C`, `0x1D`, `0x1F`, `0x20`, `0x21`, `0x22`, `0x28`, `0x32`, `0x33`, `0x34`, `0x35`, `0x46`, `0x64`, `0x65`, `0x66`, `0x67`, `0x68`, `0x69`, `0x82`, `0xC9` local, `0xCA`, `0xFA`, `0xFE`, `0xFF`).
- **`mc125_audio`**: RIFF WAV decoder (PCM 8/16/24-bit + IEEE 32-bit float), optional OGG Vorbis decoder, `sound_bank::load_from_zip`, material-based block break/step sounds, 3D `play_key_at`, `null_audio_backend`, and RAII `openal_audio_backend` (32 sources).
- **`mc125_world_state`**:
  - `chunk_section`, `chunk_column`, `world_cache` (`block_light`/`sky_light` + 2-phase BFS `relight_block`).
  - `inventory`: 9-slot `hotbar`, 36-slot `player_inventory` (+ 4 armor & cursor click/split/merge).
  - `crafting` & `furnace`: 36 shaped recipes + smelting recipes, 200-tick furnace simulation, interactive overlays (`E`/`F`).
  - `block_ticks`: FIFO scheduler for fluids, obsidian/cobble reactions, redstone wire/torch/repeater (`93`/`94`), buttons (`77`), pressure plates (`70`/`72`), beds (`26`), pistons (`29`/`33`/`34`), TNT (`46`), note blocks (`25`), and dispensers (`23`).
  - `minecart` & boats: minecart rail physics (`27`/`28`/`66`) and boat buoyancy/drag (`333`).
  - `enchant_potion`: vanilla enchantment bonuses/unbreaking and `effect_tracker` (speed, slowness, haste, strength, regeneration, fire resistance, poison).
  - `worldgen`: 7 biome IDs (`0/1/2/4/5/6/7`), dungeons, simple village houses, oak/birch/spruce trees, ore veins, spherical cave carving, Nether portal frame detection/activation, and End portal ring.
  - `mobs`, `item_drops`, `particles`, `projectiles` (arrows, snowballs, eggs, ender pearls), `tools`, `player_vitals` (health/food/air/fall/drowning/armor defense reduction/respawn), `weather`, `tick_clock`, `entity_tracker`, `local_world` (Anvil `.mca` + `level.dat` + `Furnace`/`Chest` NBT), `raycast`, `physics` (vanilla 20 Hz constants: gravity `-32.0 m/s²`, drag `0.9800000190734863`, jump `8.4 m/s`, terminal `-78.4 m/s`, ground friction `0.6*0.91`, air drag `0.91`, sprint/sneak + edge-guard, water buoyancy/swim, ladder climb/hold, `0.5` step-up).
- **`mc125_ui`** (inside `mc125_world_state`): `screen_manager`, `chat_manager`, `ui_controller` (`layout_screen_buttons`, `apply_menu_action`, `chat_input`, `hit_test_inventory_slot`, `build_window_click_packet` `0x66`).
- **`mc125_render`**: `chunk_mesher` (opaque + translucent pass, biome tint, AO/lighting), `mob_models` (articulated meshes for `pig`, `sheep`, `cow`, `chicken`, `creeper`, `skeleton`, `spider`, `zombie`), `bitmap_font` (16×16 with `§` stripping), `ui_mesh` (separated `ui_overlay_layers` for untextured boxes vs. `font/default.png` glyphs), `chunk_mesher` (including crossed plant quads for tallgrass/flowers/saplings/mushrooms/crops), `vulkan_render_backend` (Vulkan 1.2 + SPIR-V + swapchain + depth buffer + `terrain.png` descriptor set), and multi-backend `renderer` (`gl_1x_fixed`, `gl_2x_compat`, `gl_3x_4x_core`, sky/sun/moon/clouds/stars, HUD, particles/projectiles).
- **`mc125_platform`**: `input_state` (movement, look, hotbar, UI/chat/mouse/shift bindings), `glfw_window` (GL fallback `4.6 → 1.0`, char/key/mouse callbacks, `set_cursor_captured`), `sdl3_gamepad` (gamepad-only).
- **`mc125_client_net` / `mc125_client`**: cross-platform Winsock2/POSIX `tcp_client`, persistent `client_session`, and CLI modes (`ping`, `connect`, `play`, `singleplayer`).

## Remaining Parity Gaps

- **Protocol 29**: 24 packet IDs missing from enum (`0x07`, `0x11`, `0x13`, `0x16`, `0x17`, `0x19`, `0x1A`, `0x1E`, `0x23`, `0x26`, `0x27`, `0x29`, `0x2A`, `0x2B`, `0x36`, `0x3C`, `0x3D`, `0x47`, `0x6A`, `0x6B`, `0x6C`, `0x83`, `0x84`, `0xC8`) plus `0x05`/`0x12` S→C handlers and pushing `0xC9`.
- **Blocks / Items / Tile Entities**: vertical/quasi-connectivity redstone, metadata fluid heights, signs (`63`/`68`), double chests, crop growth, chargeable bow, buckets, fishing rod, maps/discs, remaining recipes, enchanting table (`116` + `0x6C`), brewing stand (`117`), extra tile-entity NBT.
- **Entities / Render**: remaining vanilla mobs (`enderman`, `blaze`, `ghast`, `zombie_pigman`, `magma_cube`, `slime`, `silverfish`, `cave_spider`, `ender_dragon`, `squid`, `wolf`, `ocelot`, `villager`, `snow_golem`, `iron_golem`), 3D minecart/boat/XP/painting meshes, hurt/attack/first-person hand animations.
- **Worldgen**: remaining 8+ biome IDs (snow/ice, jungle, extreme hills, mushroom island, beach/hills), 3D Perlin caves/ravines, jungle trees, multi-building villages, mineshafts, strongholds.
- **UI / CI**: full interactive screen persistence (`options.txt`, `servers.dat`), multiplayer `0x66` drag-and-drop dispatch, OpenAL/Vorbis `-dev` packaging, full Vulkan frame-loop presentation switching in `main.cpp`, rotating title panorama + `gui/gui.png` slices, and seed-exact MC 1.2.5 Perlin/structure worldgen.

## Build & Test

```bash
# Headless build with ASan/UBSan
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMC125_SANITIZE=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
python3 scripts/run_compat_tests.py
python3 scripts/verify_clean_room.py
```

Optional backends (Debian/Ubuntu packages: `libopenal-dev`, `libvorbis-dev`):

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DMC125_ENABLE_GLFW=ON \
  -DMC125_ENABLE_SDL3_GAMEPAD=ON \
  -DMC125_ENABLE_OPENAL=ON \
  -DMC125_ENABLE_VORBIS=ON
cmake --build build -j
```

## Packaging Your Own Assets

```bash
python3 scripts/extract_user_assets.py --jar /path/to/1.2.5.jar
# outputs ./assets/assets.zip (gitignored)
```

## CLI Usage

```bash
# Server list ping (0xFE)
./build/mc125_client ping 127.0.0.1 25565

# Headless protocol 29 session
./build/mc125_client connect 127.0.0.1 25565 Steve --max-packets 20

# Visual multiplayer client (non-blocking network + camera input + 0x0E/0x0F + OpenGL 1.0-4.x)
./build/mc125_client play 127.0.0.1 25565 Steve --assets ./assets/assets.zip --width 1280 --height 720

# Functional single-player world (procedural or flat, dynamic chunk streaming, AABB physics, break/place, Anvil save)
./build/mc125_client singleplayer ./worlds/MyWorld --seed 12345 --terrain procedural --assets ./assets/assets.zip --width 1280 --height 720
```
