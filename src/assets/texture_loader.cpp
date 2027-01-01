#include "mc125/assets/texture_loader.h"

namespace mc125::assets {

std::optional<image_rgba8> load_png_from_zip(
    const zip_reader& archive,
    const std::string& entry_name) {
    const auto raw_bytes = archive.read_entry(entry_name);
    if (!raw_bytes.has_value()) {
        return std::nullopt;
    }
    return decode_png_rgba8(*raw_bytes);
}

std::optional<image_rgba8> load_terrain_atlas(const zip_reader& archive) {
    return load_png_from_zip(archive, "terrain.png");
}

std::optional<image_rgba8> load_font_atlas(const zip_reader& archive) {
    return load_png_from_zip(archive, "font/default.png");
}

std::optional<image_rgba8> load_gui_atlas(const zip_reader& archive) {
    return load_png_from_zip(archive, "gui/gui.png");
}

std::optional<image_rgba8> load_icons_atlas(const zip_reader& archive) {
    return load_png_from_zip(archive, "gui/icons.png");
}

std::optional<image_rgba8> load_dirt_background(const zip_reader& archive) {
    return load_png_from_zip(archive, "gui/background.png");
}

std::optional<image_rgba8> load_inventory_gui(const zip_reader& archive) {
    return load_png_from_zip(archive, "gui/inventory.png");
}

std::optional<image_rgba8> load_title_logo(const zip_reader& archive) {
    return load_png_from_zip(archive, "title/mclogo.png");
}

}  // namespace mc125::assets
