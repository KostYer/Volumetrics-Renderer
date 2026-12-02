#include "assets/texture_mips.h"

#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
struct Scratch
{
    std::filesystem::path path;
    Scratch()
    {
        path = std::filesystem::temp_directory_path() /
            ("vr-mip-cache-test-" + std::to_string(std::random_device{}()));
        require(std::filesystem::create_directory(path), "Cannot create isolated mip test directory");
    }
    ~Scratch()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};
bool equal(const std::vector<vr::MipImage>& a, const std::vector<vr::MipImage>& b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].width != b[i].width || a[i].height != b[i].height || a[i].pixels != b[i].pixels) return false;
    return true;
}
void check_miss_then_hit(const vr::ImportedImage& image, const std::filesystem::path& directory)
{
    const auto expected = vr::decode_image_mips(image);
    bool hit = true;
    require(equal(vr::load_image_mips_cached(image, directory, &hit), expected) && !hit,
        "New/changed/damaged mip entry did not regenerate exact original pixels");
    require(equal(vr::load_image_mips_cached(image, directory, &hit), expected) && hit,
        "Mip cache did not reuse exact decoded pixels");
}
}

int main(int argc, char** argv)
{
    try
    {
        Scratch scratch;
        const auto directory = scratch.path / "mips";
        // 2x2 RGBA PNG, black/white columns: linear and sRGB averaging differ.
        vr::ImportedImage image{"Black and white", {
            137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,6,0,0,0,114,182,13,36,
            0,0,0,17,73,68,65,84,120,156,99,96,96,96,248,15,2,12,48,6,0,74,199,9,247,64,237,11,49,
            0,0,0,0,73,69,78,68,174,66,96,130}, true};
        const auto color = vr::decode_image_mips(image);
        require(color.size() == 2 && color[1].pixels[0] == 188 && color[1].pixels[3] == 255,
            "Color mips lost linear-light RGB averaging or linear alpha");
        check_miss_then_hit(image, directory);
        const auto entry = std::filesystem::directory_iterator(directory)->path();
        auto data = image;
        data.srgb = false;
        require(vr::decode_image_mips(data)[1].pixels[0] == 128, "Data mips must average without sRGB decoding");
        check_miss_then_hit(data, directory);
        auto changed = image;
        changed.encoded_bytes.push_back(0); // WIC allows trailing bytes; source content still changes.
        check_miss_then_hit(changed, directory);
        auto renamed = image;
        renamed.name = "Renamed image, same data";
        bool hit = false;
        require(equal(vr::load_image_mips_cached(renamed, directory, &hit), color) && hit,
            "Image rename unnecessarily invalidated prepared data");
        {
            std::fstream file(entry, std::ios::binary | std::ios::in | std::ios::out);
            file.seekp(-1, std::ios::end);
            file.put(char{0});
        }
        check_miss_then_hit(image, directory);
        std::filesystem::resize_file(entry, 12);
        check_miss_then_hit(image, directory);
        for (const auto field : {1, 4, 6})
        {
            std::fstream file(entry, std::ios::binary | std::ios::in | std::ios::out);
            const auto invalid = (std::numeric_limits<std::uint64_t>::max)();
            file.seekp(field * sizeof(std::uint64_t));
            file.write(reinterpret_cast<const char*>(&invalid), sizeof(invalid));
            file.close();
            check_miss_then_hit(image, directory);
        }
        const auto blocked = scratch.path / "blocked";
        { std::ofstream file(blocked); file << "not a directory"; }
        require(equal(vr::load_image_mips_cached(image, blocked / "mips", &hit), color) && !hit,
            "Storage failure must preserve decoding");
        require(equal(vr::load_image_mips_cached(image, {}, &hit), color) && !hit,
            "Disabled cache must preserve decoding");

        // Exercise every real scene color/data map, not only the tiny PNG fixture.
        require(argc > 0, "Missing executable path");
        const auto runtime = std::filesystem::absolute(argv[0]).parent_path();
        const auto scene = vr::load_glb_scene(runtime / "assets/scenes/scene_1.glb");
        for (const auto& real : scene.images) check_miss_then_hit(real, directory);
        std::cout << "All real color/data mip bytes, cache reuse/invalidation, filtering and recovery passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
