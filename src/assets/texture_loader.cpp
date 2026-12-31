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

}  // namespace mc125::assets
