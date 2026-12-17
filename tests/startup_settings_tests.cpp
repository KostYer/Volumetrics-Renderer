#include "scene/startup_settings.h"
#include "scene/scene.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <cmath>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct ScratchDirectory
{
    std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("vr-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ScratchDirectory() { std::filesystem::create_directories(path / "assets/scenes"); }
    ~ScratchDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

void write_file(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream output(path, std::ios::binary);
    output << text;
    require(output.good(), "Cannot write settings fixture");
}
}

int main()
{
    try
    {
        ScratchDirectory scratch;
        const auto settings = scratch.path / "settings.ini";
        require(vr::load_startup_settings(settings).scene == 0, "Missing settings must default to scene 0");
        // Path selection only: these files deliberately contain no geometry.
        write_file(scratch.path / "assets/scenes/scene_0.glb", "fixture 0");
        write_file(scratch.path / "assets/scenes/scene_7.glb", "fixture 7");
        require(vr::resolve_startup_scene(scratch.path).filename() == "scene_0.glb", "Default scene path wrong");
        write_file(settings, "\xEF\xBB\xBF# comment\r\n\t scene = 7 ; selected scene\r\n");
        require(vr::load_startup_settings(settings).scene == 7, "Whitespace/BOM/comments not accepted");
        require(vr::resolve_startup_scene(scratch.path) == scratch.path / "assets/scenes/scene_7.glb",
            "Selection must use supplied runtime directory, independent of working directory");
        write_file(settings, "# empty settings use scene 0\n");
        require(vr::load_startup_settings(settings).scene == 0, "Empty settings default wrong");

        for (const auto* invalid : {"scene = -1", "scene = 1.5", "scene = ../7", "scene = 7abc",
                 "scene = 4294967296", "scene =", "scene 7", "scnee = 7", "scene = 0\nscene = 7"})
        {
            write_file(settings, invalid);
            bool rejected = false;
            try { (void)vr::load_startup_settings(settings); }
            catch (const std::runtime_error& error)
            {
                rejected = std::string(error.what()).find("settings.ini:") != std::string::npos;
            }
            require(rejected, "Invalid settings must report file and line");
        }
        write_file(settings, "scene = 4294967295\n");
        require(vr::load_startup_settings(settings).scene == 4294967295u, "Maximum scene number rejected");
        write_file(settings, "scene = 8\n");
        bool missing_scene = false;
        try { (void)vr::resolve_startup_scene(scratch.path); }
        catch (const std::runtime_error& error)
        {
            const std::string message = error.what();
            missing_scene = message.find("scene_8.glb") != std::string::npos &&
                message.find("settings.ini") != std::string::npos;
        }
        require(missing_scene, "Missing selected scene must name the asset and settings file");

        const auto preset_path = scratch.path / "assets/scenes/scene_7.ini";
        require(!vr::load_scene_defaults(preset_path).camera, "Missing scene preset must preserve automatic framing");
        require(!vr::load_scene_defaults(preset_path).background_color,
            "Missing background must preserve existing scene color");
        write_file(preset_path, "ray_color = 1.5, 0.75, 0.25\n");
        require(vr::load_scene_defaults(preset_path).ray_color == std::array<float, 3>{1.5f, 0.75f, 0.25f},
            "Ray tint must retain linear HDR values");
        write_file(preset_path, "ray_softness = 7\nray_width = 1.6\nray_falloff = 6, 0.45\n");
        const auto rays = vr::load_scene_defaults(preset_path);
        require(rays.ray_softness == 7.0f && rays.ray_width == 1.6f, "Canopy shape preset");
        require(rays.ray_falloff == std::array<float, 2>{6.0f, 0.45f}, "Canopy falloff preset");
        require(!rays.ray_glow, "Glow must be opt-in");
        write_file(preset_path, "ray_glow = -3, 8, -2, 12\n");
        require(vr::load_scene_defaults(preset_path).ray_glow == std::array<float, 4>{-3, 8, -2, 12},
            "Glow anchor and gain must load without a spotlight");
        write_file(preset_path, "background_color = 0, 0, 0\n");
        const auto black = vr::load_scene_defaults(preset_path);
        require(black.background_color && *black.background_color == std::array<float, 3>{0, 0, 0} &&
            !black.camera, "Background-only preset must not require a camera");
        write_file(preset_path, "background_color = 0.1, 0.2, 2\n");
        require((*vr::load_scene_defaults(preset_path).background_color)[2] == 2,
            "Background must retain linear HDR values");
        write_file(preset_path, "camera_position = 25, 6, -6\ncamera_angles = -90, -5\n"
            "directional_light_angles = 45, 50\n");
        const auto preset = vr::load_scene_defaults(preset_path);
        require(preset.camera && preset.directional_light_angles, "Scene preset was not loaded");
        vr::Scene scene;
        scene.apply_defaults(preset);
        const auto expected_camera = scene.camera_frame().camera;
        const auto expected_light = scene.directional_light();
        require(std::abs(expected_camera.position[0] - 25.0f) < 0.0001f &&
            std::abs(expected_camera.yaw_radians + 1.57079633f) < 0.0001f &&
            std::abs(expected_camera.pitch_radians + 0.08726646f) < 0.0001f,
            "Scene camera preset/degree conversion failed");
        require(std::abs(expected_light.direction_to_light[0] - 0.45451948f) < 0.0001f &&
            std::abs(expected_light.direction_to_light[1] - 0.76604444f) < 0.0001f &&
            std::abs(expected_light.direction_to_light[2] - 0.45451948f) < 0.0001f,
            "Scene light azimuth/elevation conversion failed");
        vr::InputState move;
        move.forward = move.light_right = true;
        move.delta_seconds = 0.1f;
        scene.update(move);
        require(scene.camera_frame().camera.position[0] < expected_camera.position[0],
            "Preset camera forward axis is incorrect");
        vr::InputState reset;
        reset.reset_camera = reset.reset_light = true;
        scene.update(reset);
        const auto restored = scene.camera_frame().camera;
        for (int axis = 0; axis < 3; ++axis)
        {
            require(std::abs(restored.position[axis] - expected_camera.position[axis]) < 0.0001f,
                "R did not restore scene camera position");
            require(std::abs(scene.directional_light().direction_to_light[axis] -
                expected_light.direction_to_light[axis]) < 0.0001f, "Home did not restore scene light");
        }
        require(restored.yaw_radians == expected_camera.yaw_radians &&
            restored.pitch_radians == expected_camera.pitch_radians, "R did not restore scene camera orientation");
        require(!scene.point_light().enabled && !scene.spot_light().enabled,
            "Scene defaults must keep local lights disabled");
        write_file(preset_path, "spot_position = 10 16 5\nspot_direction = -12 -14 -11\n"
            "spot_color = 1 1 1\nspot_settings = 220 23 32 45\n");
        const auto spot_preset = vr::load_scene_defaults(preset_path);
        require(spot_preset.spotlight && spot_preset.spotlight->enabled &&
            spot_preset.spotlight->range == 45 && spot_preset.spotlight->intensity == 220,
            "Spotlight preset did not retain range/intensity/enabled state");
        const auto& spot_direction = spot_preset.spotlight->direction_world;
        require(std::abs(std::hypot(spot_direction[0], spot_direction[1], spot_direction[2]) - 1.0f) < 0.0001f,
            "Spotlight preset direction was not normalized");
        for (const auto* invalid : {"camera_position = 1 2 3", "camera_angles = 0 0",
                 "camera_position = 1 2\ncamera_angles = 0 0", "camera_angles = 0 90",
                 "directional_light_angles = 0 90", "directional_light_angles = 0 30 extra",
                 "directional_light_angles = 0 30\ndirectional_light_angles = 0 40", "unknown = 1",
                 "background_color = 0 0", "background_color = 0 0 0 1", "background_color = -1 0 0",
                 "background_color = nan 0 0", "background_color = inf 0 0",
                 "ray_color = -1 1 1", "ray_color = 1 1", "ray_color = 1 1 1\nray_color = 0 0 0",
                 "ray_softness = -1", "ray_softness = 17", "ray_softness = 0\nray_softness = 1",
                 "ray_width = 0", "ray_width = 3.1", "ray_width = 1 2", "ray_width = 1\nray_width = 2",
                 "ray_falloff = 0 1", "ray_falloff = 6 -1", "ray_falloff = 6 1.1", "ray_falloff = 6",
                 "ray_falloff = 6 0\nray_falloff = 6 1",
                 "ray_glow = 0 1 2", "ray_glow = 0 1 2 -1", "ray_glow = 0 1 2 0\nray_glow = 0 1 2 1",
                 "background_color = 0 0 0\nbackground_color = 1 1 1",
                 "spot_position = 0 1 2", "spot_direction = 0 0 0", "spot_settings = 2 35 20 40",
                 "spot_settings = 2 10 90 40", "spot_settings = 2 10 20 0",
                 "spot_color = -1 1 1", "spot_position = 0 1 2\nspot_position = 0 1 2"})
        {
            write_file(preset_path, invalid);
            bool rejected = false;
            try { (void)vr::load_scene_defaults(preset_path); }
            catch (const std::runtime_error& error)
            { rejected = std::string(error.what()).find("scene_7.ini") != std::string::npos; }
            require(rejected, "Invalid scene defaults must name the settings file");
        }
        std::cout << "Startup settings checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
