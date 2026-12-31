# mc12

Clean-room C++17 implementation of **vanilla Minecraft 1.2.5** (MCP 6.2, network protocol version 29, Anvil region format 19133).

- **Client + functional Singleplayer** (no dedicated server, no Forge/FML, no jar mods).
- Binary-compatible with external vanilla Minecraft 1.2.5 servers.
- **OpenGL 1.0–4.x renderer**: minimum OpenGL 1.0 fixed-function fallback, compatibility path for 2.x, and automatic 3.x/4.x Core pipeline (VAO/VBO/EBO + version-matched GLSL shaders loaded via `glfwGetProcAddress`).
- **Graphics / windowing / keyboard / mouse**: **GLFW** (`-DMC125_ENABLE_GLFW=ON`).
- **Gamepad / controller compatibility only**: **SDL3** (`-DMC125_ENABLE_SDL3_GAMEPAD=ON`).
- Assets are loaded from a single user-packaged `assets/assets.zip` archive (gitignored, not included in this repository).
- CI matrix (`.github/workflows/ci.yml`): **Linux x64, Linux arm64, Windows x64, Windows arm64**.

## Implemented Modules

- **`mc125_core_io`**: big-endian binary reader/writer, Modified UTF-8 (`0xC0 0x80` null), Java UTF-16BE with surrogate pairs.
- **`mc125_java_rng`**: exact 48-bit `java.util.Random` LCG (`0x5DEECE66DULL`, `0xBULL`).
- **`mc125_registries`**: vanilla MC 1.2.5 block registry (IDs 0–122: name, solid, opaque, light opacity/emission, render shape).
- **`mc125_assets`**: clean-room ZIP reader (Stored `0` / Deflate `8` + CRC32), clean-room PNG decoder (8-bit non-interlaced, color types `0/2/3/4/6`, `PLTE` + `tRNS`, scanline filters `0..4`, `zlib`), and `texture_loader` (`load_png_from_zip`, `load_terrain_atlas`).
- **`mc125_nbt`**: NBT tags `0–11` (including `TAG_Int_Array`) with gzip/zlib compression.
- **`mc125_storage_anvil`**: `.mca` 32×32 chunk region reader/writer (2×4 KiB header sectors, timestamps, zlib/gzip).
- **`mc125_protocol_29`**: binary codecs for `0x00`, `0x01`, `0x02`, `0x03`, `0x04`, `0x05`, `0x06`, `0x08`, `0x09`, `0x0A`, `0x0B`, `0x0C`, `0x0D`, `0x0E`, `0x0F`, `0x10`, `0x12`, `0x14`, `0x15`, `0x18`, `0x1C`, `0x1D`, `0x1F`, `0x20`, `0x21`, `0x22`, `0x28`, `0x32`, `0x33`, `0x34`, `0x35`, `0x46`, `0x64`, `0x65`, `0x66`, `0x67`, `0x68`, `0x69`, `0x82`, `0xCA`, `0xFA`, `0xFE`, `0xFF`.
- **`mc125_world_state`**:
  - `chunk_section`, `chunk_column`, `world_cache` (`block_light`/`sky_light` accessors + 2-phase BFS `relight_block`).
  - `inventory`: 9-slot `hotbar`, 36-slot `player_inventory` (+ 4 armor & cursor click/split/merge), and `item_stack` (max 64).
  - `crafting` & `furnace`: 36 vanilla MC 1.2.5 shaped recipes (basics, wood/stone/iron/diamond tools, iron armor, bow/arrows/rails) plus smelting recipes, 200-tick furnace simulation, and interactive singleplayer overlays (`E`/`F`, crafting table `58`, furnace `61`/`62`).
  - `entity_tracker`: multiplayer entity state (`player`, `mob`, `pickup`) with fixed-point positions, velocity, and 3D box rendering.
  - `weather`: `0x46` rain state machine with smooth `rain_strength` ramp and sky darkening.
  - `tick_clock`: fixed-timestep 20 TPS (50 ms/tick) accumulator for singleplayer simulation.
  - `block_ticks`: FIFO `block_tick_scheduler` for water/lava flow, decay, obsidian/cobblestone reactions, and basic redstone wire/torch/repeater (`93`/`94`) propagation wired into the singleplayer loop.
  - `item_drops`: singleplayer dropped item physics (gravity, floor collision, pickup delay, 6000-tick despawn), hotbar pickup, and 3D entity box rendering.
  - `mobs`: passive (`pig`, `sheep`, `cow`, `chicken`) and hostile (`zombie`, `skeleton`, `creeper`, `spider`) mob manager with deterministic wander/chase AI, melee cooldowns, gravity, health/damage, and 3D rendering.
  - `tools`: vanilla MC 1.2.5 tool durability tiers, mining speed multipliers, and breakage.
  - `particles`: `particle_manager` for block debris, smoke, flame, and splash particles.
  - `projectiles`: arrow physics (gravity, drag, block stick, mob hit/damage).
  - `player_vitals`: health/food/air survival state, vanilla fall damage, drowning, exhaustion/eating/regen, hurt cooldown, and respawn wired into singleplayer.
  - `local_world`: single-player superflat, procedural overworld, Nether (`dim -1`), and End (`dim 1`) terrain generation (`java_random`), gzipped NBT `level.dat` (`version = 19133`, with `Player.Pos` and `Player.Inventory` persistence), and Anvil `.mca` save/load (including `Furnace` and `Chest` `TileEntities` persistence).
  - `raycast`: 3D voxel DDA (`raycast_blocks`) for breaking/placing blocks with normal and adjacent coordinates.
  - `physics`: `player_body` (`0.6 × 1.8`, eye `1.62`) with gravity, jump, and axis-separated AABB world collision.
- **`mc125_ui`** (inside `mc125_world_state`): `screen_manager` state machine (`title`, `world_select`, `server_list`, `playing`, `paused`, `options`, `dead`) and `chat_manager` (`§` strip, 100-char cap, rolling history).
- **`mc125_audio`** (inside `mc125_world_state`): headless-safe `sound_engine` event queue with vanilla asset keys (`dig.stone`, `random.pop`, `damage.hit`, etc.), volume clamping, and mute control.
- **`mc125_render`**: `chunk_mesher` (opaque face culling, 16×16 `terrain.png` UV atlas, `block_light`/`sky_light` sampling, smooth shading + vertex AO + quad diagonal flip) and multi-backend `renderer` (`gl_1x_fixed`, `gl_2x_compat`, `gl_3x_4x_core`, `terrain.png` texture upload from `assets.zip`, 2D crosshair + 9-slot hotbar HUD overlay with textured icons and stack counts).
- **`mc125_platform`**: `input_state` (deadzone + clamping), `glfw_window` (GL version fallback `4.6 → 1.0`, relative mouse-look, keys `1–9` and scroll wheel hotbar selection), `sdl3_gamepad` (gamepad-only).
- **`mc125_client_net` / `mc125_client`**: cross-platform Winsock2/POSIX `tcp_client` with non-blocking `select()` readiness check, persistent `client_session` (auto-reply `0x00`, auto-echo `0x0D`, `0x0E`/`0x0F`/`0x10` helpers, `0x67`/`0x68` hotbar sync with optional NBT slot blobs, callbacks), and CLI modes (`ping`, `connect`, `play`, `singleplayer`).

## Build & Test

```bash
# Headless build with ASan/UBSan
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMC125_SANITIZE=ON
cmake --build build
ctest --test-dir build --output-on-failure
python3 scripts/run_compat_tests.py
python3 scripts/verify_clean_room.py
```

To enable graphical windowing and OpenGL rendering (and optional SDL3 gamepad support):

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMC125_ENABLE_GLFW=ON
# optional: -DMC125_ENABLE_SDL3_GAMEPAD=ON
cmake --build build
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
