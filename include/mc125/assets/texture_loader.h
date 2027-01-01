#pragma once

#include "mc125/assets/png_decoder.h"
#include "mc125/assets/zip_reader.h"

#include <optional>
#include <string>

namespace mc125::assets {

// Reads an entry from a ZIP archive and decodes it as an 8-bit RGBA image.
[[nodiscard]] std::optional<image_rgba8> load_png_from_zip(
    const zip_reader& archive,
    const std::string& entry_name);

// Convenience helpers for vanilla MC 1.2.5 textures inside user-supplied assets.zip / minecraft.jar.
[[nodiscard]] std::optional<image_rgba8> load_terrain_atlas(const zip_reader& archive);
[[nodiscard]] std::optional<image_rgba8> load_font_atlas(const zip_reader& archive);
[[nodiscard]] std::optional<image_rgba8> load_gui_atlas(const zip_reader& archive);
[[nodiscard]] std::optional<image_rgba8> load_icons_atlas(const zip_reader& archive);
[[nodiscard]] std::optional<image_rgba8> load_dirt_background(const zip_reader& archive);
[[nodiscard]] std::optional<image_rgba8> load_inventory_gui(const zip_reader& archive);
[[nodiscard]] std::optional<image_rgba8> load_title_logo(const zip_reader& archive);

}  // namespace mc125::assets
