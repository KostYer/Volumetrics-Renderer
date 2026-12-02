#pragma once

#include "assets/gltf_import.h"

namespace vr
{
struct MipImage
{
    std::uint32_t width = 1, height = 1;
    std::vector<std::uint8_t> pixels{255, 255, 255, 255};
};

// Color mips average in linear light; data maps average stored values directly.
std::vector<MipImage> decode_image_mips(const ImportedImage& image);
std::vector<MipImage> load_image_mips_cached(const ImportedImage& image,
    const std::filesystem::path& directory, bool* cache_hit = nullptr);
}
