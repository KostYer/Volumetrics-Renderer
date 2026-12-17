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
    SpotLight spotlight;
    bool has_spot_position = false, has_spot_direction = false;
    bool has_spot_color = false, has_spot_settings = false;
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
        const bool angles = key == "camera_angles";
        const bool light = key == "directional_light_angles";
        const bool background = key == "background_color";
        const bool ray_color = key == "ray_color";
        const bool softness = key == "ray_softness";
        const bool width = key == "ray_width";
        const bool falloff = key == "ray_falloff";
        const bool glow = key == "ray_glow";
        const bool spot_position = key == "spot_position";
        const bool spot_direction = key == "spot_direction";
        const bool spot_color = key == "spot_color";
        const bool spot_settings = key == "spot_settings";
        if (!position && !angles && !light && !background && !ray_color && !softness && !width && !falloff && !spot_position &&
            !glow && !spot_direction && !spot_color && !spot_settings) fail("Unknown scene-default setting.");
        if ((position && has_position) || (angles && has_angles) ||
            (light && defaults.directional_light_angles) ||
            (ray_color && defaults.ray_color) ||
            (softness && defaults.ray_softness) || (width && defaults.ray_width) ||
            (falloff && defaults.ray_falloff) ||
            (glow && defaults.ray_glow) ||
            (background && defaults.background_color) || (spot_position && has_spot_position) ||
            (spot_direction && has_spot_direction) || (spot_color && has_spot_color) ||
            (spot_settings && has_spot_settings)) fail("Duplicate scene-default setting.");
        std::string values(trim(text.substr(equals + 1)));
        std::replace(values.begin(), values.end(), ',', ' ');
        std::istringstream tokens(values);
        tokens.imbue(std::locale::classic());
        float numbers[4]{};
        int count = 3;
        if (softness || width) count = 1;
        else if (angles || light || falloff) count = 2;
        else if (spot_settings || glow) count = 4;
        for (int i = 0; i < count; ++i)
            if (!(tokens >> numbers[i]) || !std::isfinite(numbers[i])) fail("Expected finite numeric values.");
        std::string extra;
        if (tokens >> extra) fail("Too many values in scene-default setting.");
        constexpr float radians_per_degree = std::numbers::pi_v<float> / 180.0f;
        if (position)
        {
            std::copy_n(numbers, 3, camera.position);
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
        else if (glow)
        {
            if (numbers[3] < 0) fail("ray_glow strength must be non-negative.");
            defaults.ray_glow = std::array<float, 4>{numbers[0], numbers[1], numbers[2], numbers[3]};
        }
        else if (falloff)
        {
            if (numbers[0] <= 0 || numbers[1] < 0 || numbers[1] > 1)
                fail("ray_falloff requires a positive height and ground brightness in [0, 1].");
            defaults.ray_falloff = std::array<float, 2>{numbers[0], numbers[1]};
        }
        else if (softness)
        {
            if (numbers[0] < 0 || numbers[0] > 16) fail("ray_softness must be in [0, 16].");
            defaults.ray_softness = numbers[0];
        }
        else if (width)
        {
            if (numbers[0] < 1 || numbers[0] > 3) fail("ray_width must be in [1, 3].");
            defaults.ray_width = numbers[0];
        }
        else if (background || ray_color)
        {
            if (numbers[0] < 0 || numbers[1] < 0 || numbers[2] < 0)
                fail("RGB must be non-negative linear values.");
            auto& color = background ? defaults.background_color : defaults.ray_color;
            color = std::array<float, 3>{numbers[0], numbers[1], numbers[2]};
        }
        else if (spot_position)
        {
            std::copy_n(numbers, 3, spotlight.position_world);
            has_spot_position = true;
        }
        else if (spot_direction)
        {
            const float length = std::hypot(numbers[0], numbers[1], numbers[2]);
            if (!std::isfinite(length) || length < 0.00001f) fail("Spot direction must be nonzero.");
            for (int axis = 0; axis < 3; ++axis) spotlight.direction_world[axis] = numbers[axis] / length;
            has_spot_direction = true;
        }
        else if (spot_color)
        {
            if (numbers[0] < 0 || numbers[1] < 0 || numbers[2] < 0) fail("Spot RGB must be non-negative.");
            std::copy_n(numbers, 3, spotlight.color);
            has_spot_color = true;
        }
        else if (spot_settings)
        {
            if (numbers[0] < 0 || numbers[1] < 0 || numbers[1] >= numbers[2] ||
                numbers[2] >= 89 || numbers[3] <= 0.2f) fail("Expected spot intensity>=0, 0<=inner<outer<89, range>0.2.");
            spotlight.intensity = numbers[0];
            spotlight.inner_angle_degrees = numbers[1];
            spotlight.outer_angle_degrees = numbers[2];
            spotlight.range = numbers[3];
            has_spot_settings = true;
        }
    }
    if (input.bad()) throw std::runtime_error("Error reading scene defaults: " + path.string());
    if (has_position != has_angles)
        throw std::runtime_error(path.string() + ": camera_position and camera_angles must be provided together.");
    if (has_position) defaults.camera = camera;
    if (has_spot_position || has_spot_direction || has_spot_color || has_spot_settings)
    {
        if (!has_spot_position || !has_spot_direction)
            throw std::runtime_error(path.string() + ": spot_position and spot_direction are required for a spotlight preset.");
        spotlight.enabled = true;
        defaults.spotlight = spotlight;
    }
    return defaults;
}
}
