#include "renderer/renderer.h"
#include "scene/startup_settings.h"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <cmath>

int main()
{
    const HINSTANCE instance = GetModuleHandle(nullptr);
    WNDCLASSA wc{};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = instance;
    wc.lpszClassName = "ShaftsComparison";
    RegisterClassA(&wc);
    RECT rect{0, 0, 800, 450};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
    HWND window = CreateWindowA(wc.lpszClassName, "Shafts comparison", WS_OVERLAPPEDWINDOW,
        0, 0, rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    int result = 0;
    try
    {
        wchar_t executable[MAX_PATH]{};
        GetModuleFileNameW(nullptr, executable, MAX_PATH);
        auto preset = vr::resolve_startup_scene(std::filesystem::path(executable).parent_path());
        const bool tree = preset.filename() == "scene_1.glb";
        const auto defaults = vr::load_scene_defaults(preset.replace_extension(".ini"));
        const bool authored_spot = defaults.spotlight.has_value();
        vr::Renderer renderer;
        renderer.initialize(window);
        renderer.render_first_frame();
        const auto source = renderer.read_scene_color();
        const auto depth = renderer.read_camera_depth();
        const auto save = [&](const std::string& name, const std::vector<std::uint8_t>& pixels)
        {
            std::ofstream out(name + ".ppm", std::ios::binary);
            out << "P6\n800 450\n255\n";
            for (std::size_t i = 0; i < pixels.size(); i += 4)
                out.write(reinterpret_cast<const char*>(pixels.data() + i), 3);
        };
        const auto pulse = [&](bool vr::InputState::*key)
        {
            renderer.render({});
            vr::InputState input;
            input.*key = true;
            renderer.render(input);
        };
        for (const char* density : {"noise", "uniform"})
        {
            if (std::string(density) == "uniform")
                for (int i = 0; i < 3; ++i) pulse(&vr::InputState::density_frequency_key);
            std::vector<std::uint8_t> original_transmission;
            for (unsigned mode = 0; mode < 10; ++mode)
            {
                if (renderer.shaft_experiment_mode() != mode)
                    throw std::runtime_error("F10 mode cycle is incorrect.");
                const auto output = renderer.read_presented_color();
                const auto lighting = renderer.diagnostic_frame_constants();
                const float glow_gain = mode == 9 && defaults.ray_glow ? (*defaults.ray_glow)[3] : 0.0f;
                if (lighting.canopy_glow[3] != glow_gain)
                    throw std::runtime_error("Unexpected canopy glow gain for current mode.");
                const auto falloff = defaults.ray_falloff.value_or(std::array<float, 2>{1.0f, 1.0f});
                if (mode == 9 && (lighting.fog_spot_settings[0] != falloff[0] ||
                                  lighting.fog_spot_settings[1] != falloff[1] ||
                                  lighting.fog_spot_settings[2] != defaults.ray_softness.value_or(0.0f) ||
                                  lighting.fog_spot_settings[3] != defaults.ray_width.value_or(1.0f)))
                    throw std::runtime_error("Incorrect canopy filter settings.");
                for (int c = 0; c < 3; ++c)
                {
                    const float tint = mode == 9 && defaults.ray_color ? (*defaults.ray_color)[c] : 1.0f;
                    if (lighting.fog_direct_light[c] != lighting.direct_light[c] * tint)
                        throw std::runtime_error("Incorrect directional ray tint for current mode.");
                }
                save(std::string("shaft-") + density + "-" + std::to_string(mode), output);
                if ((mode != 8 && renderer.read_scene_color() != source) || renderer.read_camera_depth() != depth)
                    throw std::runtime_error("Experiment changed the opaque pass.");
                pulse(&vr::InputState::fog_interval_preview_key);
                const auto transmission = renderer.read_presented_color();
                if (mode == 0) original_transmission = transmission;
                else if (transmission != original_transmission)
                    throw std::runtime_error("Experiment changed camera-path transmission diagnostic.");
                pulse(&vr::InputState::fog_interval_preview_key);
                if (renderer.read_presented_color() != output)
                    throw std::runtime_error("I failed to restore experiment output.");
                if (mode == 9 && tree && std::string(density) == "uniform")
                {
                    vr::InputState off;
                    off.fog_light_down = true;
                    off.delta_seconds = 1.0f;
                    renderer.render(off);
                    const auto dark = renderer.read_presented_color();
                    std::size_t lit = 0, unchanged = 0;
                    for (std::size_t p = 0; p < output.size(); p += 4)
                    {
                        lit += output[p] > dark[p] + 20;
                        unchanged += output[p] == dark[p];
                    }
                    std::cout << "Canopy: " << lit << " brightened, " << unchanged << " unchanged.\n";
                    if (lit < 100 || unchanged < 100 || renderer.read_scene_color() != source)
                        throw std::runtime_error("Expected localized directional shafts without surface changes.");
                    pulse(&vr::InputState::reset_fog_optics);
                    if (renderer.read_presented_color() != output)
                        throw std::runtime_error("Fog reset did not restore canopy shafts.");
                }
                if (mode == 8)
                {
                    if (std::string(density) == "uniform")
                    {
                        // Independent offline geometry checks can consume actual frame/depth/HDR inputs.
                        const auto frame = renderer.diagnostic_frame_constants();
                        const auto hdr = renderer.read_scene_color();
                        std::ofstream("shaft-frame.bin", std::ios::binary).write(
                            reinterpret_cast<const char*>(&frame), sizeof(frame));
                        std::ofstream("shaft-depth.bin", std::ios::binary).write(
                            reinterpret_cast<const char*>(depth.data()), depth.size() * sizeof(float));
                        std::ofstream("shaft-hdr.bin", std::ios::binary).write(
                            reinterpret_cast<const char*>(hdr.data()), hdr.size() * sizeof(float));
                    }
                    pulse(&vr::InputState::spot_shadow_key);
                    const auto no_shadows = renderer.read_presented_color();
                    save(std::string("shaft-") + density + "-8-unshadowed", no_shadows);
                    if (no_shadows == output)
                        throw std::runtime_error("Spotlight shadow bypass had no visible effect.");
                    std::size_t volume_shadow_pixels = 0;
                    for (std::size_t pixel = 0; pixel < depth.size(); ++pixel)
                        if (depth[pixel] == 1.0f && no_shadows[pixel * 4] > output[pixel * 4] + 2)
                            ++volume_shadow_pixels;
                    std::cout << density << " spotlight: " << volume_shadow_pixels
                        << " shadowed fog pixels over clear background.\n";
                    if (std::string(density) == "uniform" && volume_shadow_pixels < 100)
                        throw std::runtime_error("Spotlight shadows must affect fog, independently of surface shadowing.");
                    vr::InputState held_shadow;
                    held_shadow.spot_shadow_key = true;
                    renderer.render(held_shadow);
                    if (renderer.read_presented_color() != no_shadows)
                        throw std::runtime_error("Held F11 repeated.");
                    pulse(&vr::InputState::spot_shadow_key);
                    if (renderer.read_presented_color() != output)
                        throw std::runtime_error("Spotlight shadows did not restore.");
                    const auto spot_source = renderer.read_scene_color();
                    vr::InputState no_fog;
                    no_fog.fog_light_down = true;
                    no_fog.delta_seconds = 1.0f;
                    renderer.render(no_fog);
                    const auto without_fog = renderer.read_presented_color();
                    save(std::string("shaft-") + density + "-8-no-fog", without_fog);
                    std::size_t brighter = 0, unchanged = 0;
                    for (std::size_t pixel = 0; pixel < output.size(); pixel += 4)
                    {
                        brighter += output[pixel] > without_fog[pixel] + 2;
                        unchanged += output[pixel] == without_fog[pixel];
                    }
                    std::cout << density << " spotlight: " << brighter << " fog-brightened pixels, "
                        << unchanged << " unchanged pixels.\n";
                    if ((std::string(density) == "uniform" && brighter < 100) ||
                        (authored_spot && unchanged < 100) || renderer.read_scene_color() != spot_source)
                        throw std::runtime_error("Spot fog must brighten part of the view while preserving unlit pixels and surface HDR.");
                    pulse(&vr::InputState::reset_fog_optics);
                    if (renderer.read_presented_color() != output)
                        throw std::runtime_error("Fog optics reset did not restore spotlight.");
                    const auto spot_depth = renderer.read_spot_shadow_depth();
                    const auto occupied = std::count_if(spot_depth.begin(), spot_depth.end(),
                        [](float value) { return std::isfinite(value) && value >= 0.0f && value < 1.0f; });
                    if (occupied < 100 || static_cast<std::size_t>(occupied) == spot_depth.size())
                        throw std::runtime_error("Spot shadow map must contain geometry and clear space.");
                    pulse(&vr::InputState::spot_light_key);
                    const auto disabled = renderer.read_presented_color();
                    if (disabled == output) throw std::runtime_error("O did not disable the spotlight.");
                    vr::InputState held_spot;
                    held_spot.spot_light_key = true;
                    renderer.render(held_spot);
                    if (renderer.read_presented_color() != disabled)
                        throw std::runtime_error("Held O repeated.");
                    pulse(&vr::InputState::spot_light_key);
                    if (renderer.read_presented_color() != output)
                        throw std::runtime_error("Spotlight toggle did not restore the image.");
                    vr::InputState rotate;
                    rotate.light_right = true;
                    rotate.delta_seconds = 0.15f;
                    renderer.render(rotate);
                    if (renderer.read_spot_shadow_depth() == spot_depth || renderer.read_presented_color() == output)
                        throw std::runtime_error("Spotlight rotation did not move its shadows and beam.");
                    pulse(&vr::InputState::reset_light);
                    if (renderer.read_presented_color() != output)
                        throw std::runtime_error("Home did not restore spotlight preset.");
                    pulse(&vr::InputState::shadow_preview_key);
                    if (renderer.read_presented_color() == output)
                        throw std::runtime_error("Spotlight shadow preview did not activate.");
                    pulse(&vr::InputState::shadow_preview_key);
                    if (renderer.read_presented_color() != output)
                        throw std::runtime_error("Shadow preview did not restore output.");
                }
                pulse(&vr::InputState::shaft_experiment_key);
                vr::InputState held;
                held.shaft_experiment_key = true;
                renderer.render(held);
                if (renderer.shaft_experiment_mode() != (mode + 1) % 10)
                    throw std::runtime_error("Held F10 repeated.");
            }
        }
        for (int mode = 0; mode < 8; ++mode) pulse(&vr::InputState::shaft_experiment_key);
        renderer.resize(640, 360);
        renderer.render({});
        if (renderer.read_presented_color().size() != 640 * 360 * 4)
            throw std::runtime_error("Resize failed.");
        std::cout << "Ten modes captured for noise/uniform; directional opaque unchanged, all camera depth/I unchanged; spotlight depth, O hold, rotation, Home, H and F10/resize passed.\n";
        std::cout << "Debug-layer validation: " << (renderer.validate_debug_layer() ? "passed" : "unavailable") << '\n';
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    DestroyWindow(window);
    UnregisterClassA(wc.lpszClassName, instance);
    return result;
}
