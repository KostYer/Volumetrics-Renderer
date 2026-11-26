#include "scene/startup_settings.h"

#include <charconv>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace vr
{
namespace
{
std::string_view trim(std::string_view text)
{
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}
}

StartupSettings load_startup_settings(const std::filesystem::path& path)
{
    StartupSettings settings;
    if (!std::filesystem::exists(path)) return settings;
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot read settings: " + path.string());

    bool has_scene = false;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line))
    {
        ++line_number;
        std::string_view text = line;
        if (line_number == 1 && text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
        text = trim(text.substr(0, text.find_first_of("#;")));
        if (text.empty()) continue;

        const auto fail = [&](const char* message)
        {
            throw std::runtime_error(path.string() + ":" + std::to_string(line_number) + ": " + message);
        };
        const auto equals = text.find('=');
        if (equals == std::string_view::npos) fail("Expected scene = <non-negative integer>.");
        if (trim(text.substr(0, equals)) != "scene") fail("Unknown setting; supported key is scene.");
        if (has_scene) fail("Duplicate scene setting.");
        const auto value = trim(text.substr(equals + 1));
        if (value.empty()) fail("Scene number is missing.");
        const auto parsed = std::from_chars(value.data(), value.data() + value.size(), settings.scene);
        if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
            fail("Scene must be a non-negative integer in the range 0..4294967295.");
        has_scene = true;
    }
    if (input.bad()) throw std::runtime_error("Error reading settings: " + path.string());
    return settings;
}

std::filesystem::path resolve_startup_scene(const std::filesystem::path& runtime_directory)
{
    const auto settings = load_startup_settings(runtime_directory / "settings.ini");
    const auto path = runtime_directory / "assets/scenes" / ("scene_" + std::to_string(settings.scene) + ".glb");
    if (!std::filesystem::is_regular_file(path))
        throw std::runtime_error("Selected scene " + std::to_string(settings.scene) + " is missing: " +
            path.string() + ". Add the GLB or change scene in " + (runtime_directory / "settings.ini").string());
    return path;
}
}
