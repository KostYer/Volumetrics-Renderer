#include "scene/startup_settings.h"

#include <charconv>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <algorithm>
#include <cmath>
#include <locale>
#include <numbers>
#include <sstream>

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

SceneDefaults load_scene_defaults(const std::filesystem::path& path)
{
    SceneDefaults defaults;
    if (!std::filesystem::exists(path)) return defaults;
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot read scene defaults: " + path.string());
    CameraState camera{};
    bool has_position = false, has_angles = false;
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
        { throw std::runtime_error(path.string() + ":" + std::to_string(line_number) + ": " + message); };
        const auto equals = text.find('=');
        if (equals == std::string_view::npos) fail("Expected key = values.");
        const auto key = trim(text.substr(0, equals));
        const bool position = key == "camera_position";
        if (key == "far_plane" || key == "fog_extinction" || key == "directional_light_intensity")
        {
            std::istringstream tokens{std::string(text.substr(equals + 1))};
            tokens.imbue(std::locale::classic());
            float value;
            std::string extra;
            if (!(tokens >> value) || !std::isfinite(value) || tokens >> extra)
                fail("Expected one finite numeric value.");
            auto set = [&](std::optional<float>& target, float low, float high) {
                if (target) fail("Duplicate scene-default setting.");
                if (value < low || value > high) fail("Scene-default value out of range.");
                target = value;
            };
            if (key == "far_plane") set(defaults.far_plane, 1, 10000);
            else if (key == "fog_extinction") set(defaults.fog_extinction, 0, 0.4f);
            else set(defaults.directional_light_intensity, 0, 4);
            continue;
        }
        const bool angles = key == "camera_angles";
        const bool light = key == "directional_light_angles";
        const bool background = key == "background_color";
        if (!position && !angles && !light && !background) fail("Unknown scene-default setting.");
        if ((position && has_position) || (angles && has_angles) ||
            (light && defaults.directional_light_angles) ||
            (background && defaults.background_color)) fail("Duplicate scene-default setting.");
        std::string values(trim(text.substr(equals + 1)));
        std::replace(values.begin(), values.end(), ',', ' ');
        std::istringstream tokens(values);
        tokens.imbue(std::locale::classic());
        float numbers[3]{};
        const int count = position || background ? 3 : 2;
        for (int i = 0; i < count; ++i)
            if (!(tokens >> numbers[i]) || !std::isfinite(numbers[i])) fail("Expected finite numeric values.");
        std::string extra;
        if (tokens >> extra) fail("Too many values in scene-default setting.");
        constexpr float radians_per_degree = std::numbers::pi_v<float> / 180.0f;
        if (position)
        {
            std::copy(std::begin(numbers), std::end(numbers), std::begin(camera.position));
            has_position = true;
        }
        else if (angles)
        {
            if (std::abs(numbers[1]) > 89.0f) fail("Camera pitch must be between -89 and 89 degrees.");
            camera.yaw_radians = numbers[0] * radians_per_degree;
            camera.pitch_radians = numbers[1] * radians_per_degree;
            has_angles = true;
        }
        else if (light)
        {
            if (std::abs(numbers[1]) > 89.0f) fail("Light elevation must be between -89 and 89 degrees.");
            defaults.directional_light_angles = std::array<float, 2>{numbers[0], numbers[1]};
        }
        else
        {
            if (numbers[0] < 0 || numbers[1] < 0 || numbers[2] < 0)
                fail("Background RGB must be non-negative linear values.");
            defaults.background_color = std::array<float, 3>{numbers[0], numbers[1], numbers[2]};
        }
    }
    if (input.bad()) throw std::runtime_error("Error reading scene defaults: " + path.string());
    if (has_position != has_angles)
        throw std::runtime_error(path.string() + ": camera_position and camera_angles must be provided together.");
    if (has_position) defaults.camera = camera;
    return defaults;
}
}
