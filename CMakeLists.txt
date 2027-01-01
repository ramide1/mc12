cmake_minimum_required(VERSION 3.16)
project(mc125_client VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MC125_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MC125_BUILD_TESTS "Build GoogleTest unit and golden-binary tests" ON)
option(MC125_ENABLE_GLFW "Enable GLFW windowing, OpenGL context, and keyboard/mouse input" ON)
option(MC125_ENABLE_SDL3_GAMEPAD "Enable SDL3 strictly for gamepad/controller compatibility" OFF)
option(MC125_ENABLE_SDL2 "Enable SDL2 KMSDRM/EGL windowing and GameController backend (R36S/PortMaster)" OFF)
option(MC125_ENABLE_OPENAL "Enable OpenAL audio output backend" ON)
option(MC125_ENABLE_VORBIS "Enable libvorbisfile OGG decoding" ON)
option(MC125_USE_GLES "Target OpenGL ES 3.0 shaders for ARM/RK3326 handhelds (e.g. R36S)" OFF)
option(MC125_ENABLE_VULKAN "Enable optional Vulkan 1.2+ render backend" OFF)

add_library(mc125_compiler_flags INTERFACE)
if(MSVC)
    target_compile_options(mc125_compiler_flags INTERFACE
        /W4 /WX /permissive- /utf-8
    )
else()
    target_compile_options(mc125_compiler_flags INTERFACE
        -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion
    )
endif()

if(MC125_SANITIZE AND NOT MSVC)
    target_compile_options(mc125_compiler_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mc125_compiler_flags INTERFACE -fsanitize=address,undefined)
endif()

find_package(ZLIB REQUIRED)

# Module: core-io
add_library(mc125_core_io STATIC
    src/core/binary_io.cpp
)
target_include_directories(mc125_core_io PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_core_io PRIVATE mc125_compiler_flags)

# Module: java-rng
add_library(mc125_java_rng STATIC
    src/rng/java_random.cpp
)
target_include_directories(mc125_java_rng PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_java_rng PRIVATE mc125_compiler_flags)

# Module: registries
add_library(mc125_registries STATIC
    src/registries/blocks.cpp
    src/registries/items.cpp
)
target_include_directories(mc125_registries PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_registries PRIVATE mc125_compiler_flags)

# Module: assets (single assets.zip reader + PNG decoder)
add_library(mc125_assets STATIC
    src/assets/png_decoder.cpp
    src/assets/texture_loader.cpp
    src/assets/zip_reader.cpp
)
target_include_directories(mc125_assets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_assets
    PUBLIC ZLIB::ZLIB
    PRIVATE mc125_compiler_flags
)

# Module: nbt
add_library(mc125_nbt STATIC
    src/nbt/compression.cpp
    src/nbt/nbt.cpp
)
target_include_directories(mc125_nbt PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_nbt
    PUBLIC mc125_core_io ZLIB::ZLIB
    PRIVATE mc125_compiler_flags
)

# Module: storage-anvil
add_library(mc125_storage_anvil STATIC
    src/storage/anvil_region.cpp
)
target_include_directories(mc125_storage_anvil PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_storage_anvil
    PUBLIC mc125_nbt
    PRIVATE mc125_compiler_flags
)

# Module: protocol-29
add_library(mc125_protocol_29 STATIC
    src/protocol/protocol_29.cpp
)
target_include_directories(mc125_protocol_29 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_protocol_29
    PUBLIC mc125_core_io mc125_nbt
    PRIVATE mc125_compiler_flags
)


# Module: audio (WAV/optional-OGG decoder, sound bank, null/optional-OpenAL backend)
add_library(mc125_audio STATIC
    src/audio/audio_decoder.cpp
    src/audio/audio_backend.cpp
    src/audio/sound_engine.cpp
)
target_include_directories(mc125_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_audio
    PUBLIC mc125_assets
    PRIVATE mc125_compiler_flags
)
if(MC125_ENABLE_OPENAL)
    find_package(OpenAL REQUIRED)
    target_compile_definitions(mc125_audio PUBLIC MC125_HAVE_OPENAL)
    target_link_libraries(mc125_audio PUBLIC OpenAL::OpenAL)
endif()
if(MC125_ENABLE_VORBIS)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(VORBISFILE REQUIRED IMPORTED_TARGET vorbisfile)
    target_compile_definitions(mc125_audio PUBLIC MC125_HAVE_VORBISFILE)
    target_link_libraries(mc125_audio PUBLIC PkgConfig::VORBISFILE)
endif()

# Module: world-state
add_library(mc125_world_state STATIC
    src/world/chunk.cpp
    src/world/inventory.cpp
    src/world/crafting.cpp
    src/world/furnace.cpp
    src/world/block_ticks.cpp
    src/world/item_drops.cpp
    src/world/mobs.cpp
    src/world/projectiles.cpp
    src/world/particles.cpp
    src/world/tools.cpp
    src/world/minecart.cpp
    src/world/enchant_potion.cpp
    src/world/worldgen.cpp
    src/world/player_vitals.cpp
    src/ui/screens.cpp
    src/ui/chat.cpp
    src/ui/ui_controller.cpp
    src/world/weather.cpp
    src/world/local_world.cpp
    src/world/physics.cpp
    src/world/raycast.cpp
)
target_include_directories(mc125_world_state PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_world_state
    PUBLIC mc125_protocol_29 mc125_registries mc125_storage_anvil mc125_java_rng
    PRIVATE mc125_compiler_flags
)

# Module: render (headless chunk mesher + OpenGL 1.0-4.x renderer)
add_library(mc125_render STATIC
    src/render/chunk_mesher.cpp
    src/render/renderer.cpp
    src/render/vulkan_backend.cpp
    src/render/mob_models.cpp
    src/render/bitmap_font.cpp
    src/render/ui_mesh.cpp
)
target_include_directories(mc125_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
if(MC125_USE_GLES)
    target_compile_definitions(mc125_render PUBLIC MC125_USE_GLES)
endif()
if(MC125_ENABLE_VULKAN)
    find_package(Vulkan REQUIRED)
    target_compile_definitions(mc125_render PUBLIC MC125_HAVE_VULKAN)
    target_link_libraries(mc125_render PUBLIC Vulkan::Vulkan)
    find_program(MC125_GLSLANG_VALIDATOR glslangValidator)
    if(MC125_GLSLANG_VALIDATOR)
        set(MC125_SPV_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
        file(MAKE_DIRECTORY "${MC125_SPV_GEN_DIR}")
        set(MC125_SPV_HEADERS "")
        foreach(SHADER_PAIR "world.vert:world_vert_spv:k_world_vert_spv" "world.frag:world_frag_spv:k_world_frag_spv")
            string(REPLACE ":" ";" PAIR_LIST "${SHADER_PAIR}")
            list(GET PAIR_LIST 0 SHADER_SRC_NAME)
            list(GET PAIR_LIST 1 SHADER_HDR_BASE)
            list(GET PAIR_LIST 2 SHADER_ARR_NAME)
            set(SHADER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_SRC_NAME}")
            set(SHADER_SPV "${MC125_SPV_GEN_DIR}/${SHADER_SRC_NAME}.spv")
            set(SHADER_HDR "${MC125_SPV_GEN_DIR}/${SHADER_HDR_BASE}.h")
            add_custom_command(
                OUTPUT "${SHADER_HDR}"
                COMMAND "${MC125_GLSLANG_VALIDATOR}" -V "${SHADER_SRC}" -o "${SHADER_SPV}"
                COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/spv_to_header.py" "${SHADER_SPV}" "${SHADER_HDR}" "${SHADER_ARR_NAME}"
                DEPENDS "${SHADER_SRC}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/spv_to_header.py"
                COMMENT "Compiling SPIR-V shader ${SHADER_SRC_NAME}"
                VERBATIM
            )
            list(APPEND MC125_SPV_HEADERS "${SHADER_HDR}")
        endforeach()
        add_custom_target(mc125_vulkan_shaders DEPENDS ${MC125_SPV_HEADERS})
        add_dependencies(mc125_render mc125_vulkan_shaders)
        target_compile_definitions(mc125_render PRIVATE MC125_HAVE_VULKAN_SPIRV)
        target_include_directories(mc125_render PRIVATE "${MC125_SPV_GEN_DIR}")
    endif()
endif()
target_link_libraries(mc125_render
    PUBLIC mc125_world_state mc125_registries mc125_assets
    PRIVATE mc125_compiler_flags
)

# Module: input & platform (V2 optional GLFW graphics/input + SDL3 gamepad-only)
add_library(mc125_platform STATIC
    src/input/gamepad_sdl3.cpp
    src/platform/glfw_window.cpp
    src/platform/sdl_window.cpp
)
target_include_directories(mc125_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_platform PRIVATE mc125_compiler_flags)

if(MC125_ENABLE_GLFW)
    find_package(glfw3 REQUIRED)
    find_package(OpenGL REQUIRED)
    target_compile_definitions(mc125_platform PUBLIC MC125_HAVE_GLFW)
    target_link_libraries(mc125_platform PUBLIC glfw OpenGL::GL)
    target_compile_definitions(mc125_render PUBLIC MC125_HAVE_GLFW)
    target_link_libraries(mc125_render PUBLIC glfw OpenGL::GL)
endif()

if(MC125_ENABLE_SDL3_GAMEPAD)
    find_package(SDL3 REQUIRED)
    target_compile_definitions(mc125_platform PUBLIC MC125_HAVE_SDL3)
    target_link_libraries(mc125_platform PUBLIC SDL3::SDL3)
endif()

if(MC125_ENABLE_VULKAN)
    target_compile_definitions(mc125_platform PUBLIC MC125_HAVE_VULKAN)
    target_link_libraries(mc125_platform PUBLIC Vulkan::Vulkan)
endif()

if(MC125_ENABLE_SDL2)
    find_package(SDL2 REQUIRED)
    target_compile_definitions(mc125_platform PUBLIC MC125_HAVE_SDL2)
    target_link_libraries(mc125_platform PUBLIC SDL2::SDL2)
endif()

# Module: client-net + CLI
add_library(mc125_client_net STATIC
    src/client/session.cpp
    src/client/tcp_client.cpp
)
target_include_directories(mc125_client_net PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mc125_client_net
    PUBLIC mc125_protocol_29 mc125_nbt mc125_world_state
    PRIVATE mc125_compiler_flags
)
if(WIN32)
    target_link_libraries(mc125_client_net PUBLIC ws2_32)
endif()

add_executable(mc125_client
    src/client/main.cpp
)
target_link_libraries(mc125_client
    PRIVATE mc125_client_net mc125_render mc125_platform mc125_assets mc125_audio mc125_compiler_flags
)

if(MC125_BUILD_TESTS)
    enable_testing()
    find_package(GTest REQUIRED)

    add_executable(mc125_tests
        tests/core/test_binary_io.cpp
        tests/rng/test_java_random.cpp
        tests/registries/test_blocks.cpp
        tests/registries/test_items.cpp
        tests/assets/test_png_decoder.cpp
        tests/assets/test_texture_loader.cpp
        tests/assets/test_zip_reader.cpp
        tests/nbt/test_nbt.cpp
        tests/storage/test_anvil_region.cpp
        tests/protocol/test_protocol_29.cpp
        tests/world/test_chunk.cpp
        tests/world/test_inventory.cpp
        tests/world/test_local_world.cpp
        tests/world/test_physics.cpp
        tests/world/test_raycast.cpp
        tests/world/test_tick_clock.cpp
        tests/world/test_entity_tracker.cpp
        tests/world/test_crafting.cpp
        tests/world/test_furnace.cpp
        tests/world/test_block_ticks.cpp
        tests/world/test_item_drops.cpp
        tests/world/test_mobs.cpp
        tests/world/test_projectiles.cpp
        tests/world/test_particles.cpp
        tests/world/test_tools.cpp
        tests/world/test_minecart.cpp
        tests/world/test_enchant_potion.cpp
        tests/world/test_worldgen.cpp
        tests/world/test_player_vitals.cpp
        tests/audio/test_sound_engine.cpp
        tests/ui/test_screens.cpp
        tests/ui/test_chat.cpp
        tests/ui/test_ui_controller.cpp
        tests/world/test_weather.cpp
        tests/render/test_chunk_mesher.cpp
        tests/render/test_renderer.cpp
        tests/render/test_mob_models.cpp
        tests/render/test_ui_mesh.cpp
        tests/input/test_input_state.cpp
        tests/input/test_sdl_window.cpp
    )
    target_link_libraries(mc125_tests
        PRIVATE
            mc125_core_io
            mc125_java_rng
            mc125_registries
            mc125_assets
            mc125_audio
            mc125_nbt
            mc125_storage_anvil
            mc125_protocol_29
            mc125_world_state
            mc125_render
            mc125_platform
            GTest::gtest_main
            mc125_compiler_flags
    )

    include(GoogleTest)
    gtest_discover_tests(mc125_tests)
endif()
