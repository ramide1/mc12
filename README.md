# mc12

Clean-room C++17 implementation of the **vanilla Minecraft 1.2.5** client (network protocol version 29, Anvil 19133).

- No dedicated server, no Forge/FML, no jar mods.
- Binary-compatible with external vanilla Minecraft 1.2.5 servers.
- Graphics/windowing/keyboard/mouse backend: **GLFW** (optional V2 flag `-DMC125_ENABLE_GLFW=ON`).
- Gamepad/controller compatibility backend: **SDL3** (optional V2 flag `-DMC125_ENABLE_SDL3_GAMEPAD=ON`).
- Assets are loaded from a single user-packaged `assets.zip` archive (not included in this repository).

## Build & Test

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMC125_SANITIZE=ON
cmake --build build
ctest --test-dir build --output-on-failure
python3 scripts/run_compat_tests.py
python3 scripts/verify_clean_room.py
```

## Packaging Your Own Assets

```bash
python3 scripts/extract_user_assets.py --jar /path/to/1.2.5.jar
# outputs ./assets/assets.zip (gitignored)
```

## CLI Usage

```bash
./build/mc125_client ping 127.0.0.1 25565
./build/mc125_client connect 127.0.0.1 25565 Steve
```
