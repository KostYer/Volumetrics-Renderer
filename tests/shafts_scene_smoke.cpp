#include "shafts_scene_smoke.h"
#include "renderer/renderer.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
void require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error("Shafts scene: " + message);
}

void check_black_background(vr::Renderer& renderer)
{
    const auto depth = renderer.read_camera_depth();
    const auto color = renderer.read_scene_color();
    std::size_t background = 0, geometry = 0;
    for (std::size_t pixel = 0; pixel < depth.size(); ++pixel)
    {
        require(std::isfinite(depth[pixel]) && depth[pixel] >= 0 && depth[pixel] <= 1,
            "invalid camera depth");
        if (depth[pixel] < 1) { ++geometry; continue; }
        ++background;
        for (int channel = 0; channel < 3; ++channel)
            require(color[pixel * 4 + channel] == 0, "uncovered HDR background is not black");
    }
    require(background > 1000 && geometry > 1000, "startup view must show geometry and background");
}
}

void check_shafts_scene(vr::Renderer& renderer)
{
    renderer.render_first_frame();
    check_black_background(renderer);
    const auto baseline = renderer.read_presented_color();
    const auto source = renderer.read_scene_color();
    const auto depth = renderer.read_camera_depth();
    require(renderer.read_density_volume() == vr::generate_density_volume(), "seeded density upload differs");

    const auto pulse = [&](bool vr::InputState::*key)
    {
        renderer.render({});
        vr::InputState input;
        input.*key = true;
        renderer.render(input);
    };
    // Each mode uses the same shared path as the tree scene. Held keys must not
    // repeatedly toggle, and switching back must exactly recover the static image.
    for (const auto key : {&vr::InputState::shadow_preview_key, &vr::InputState::camera_depth_preview_key,
             &vr::InputState::hdr_debug_key, &vr::InputState::ray_preview_key,
             &vr::InputState::fog_interval_preview_key, &vr::InputState::density_slice_key,
             &vr::InputState::desaturation_key, &vr::InputState::tone_mapping_key,
             &vr::InputState::display_encoding_key})
    {
        pulse(key);
        const auto preview = renderer.read_presented_color();
        require(preview != baseline, "debug/output toggle has no visible effect");
        vr::InputState held;
        held.*key = true;
        renderer.render(held);
        require(renderer.read_presented_color() == preview, "held debug/output key toggles repeatedly");
        require(renderer.read_scene_color() == source && renderer.read_camera_depth() == depth,
            "debug/output view changed scene color or depth");
        pulse(key);
        require(renderer.read_presented_color() == baseline, "debug/output toggle did not restore image");
    }
    for (const auto key : {&vr::InputState::fog_extinction_up, &vr::InputState::fog_scattering_down,
             &vr::InputState::fog_phase_up, &vr::InputState::fog_light_up})
    {
        vr::InputState input;
        input.delta_seconds = 0.5f;
        input.*key = true;
        renderer.render(input);
        require(renderer.read_presented_color() != baseline, "fog optics control has no visible effect");
        require(renderer.read_scene_color() == source && renderer.read_camera_depth() == depth,
            "fog optics control changed surface pass");
        pulse(&vr::InputState::reset_fog_optics);
        require(renderer.read_presented_color() == baseline, "F5 did not restore fog optics");
    }
    vr::InputState clear_fog;
    clear_fog.delta_seconds = 1;
    clear_fog.fog_extinction_down = true;
    renderer.render(clear_fog);
    const auto no_fog = renderer.read_presented_color();
    std::size_t lit_fog = 0;
    for (std::size_t pixel = 0; pixel < depth.size(); ++pixel)
        if (depth[pixel] == 1)
            for (int channel = 0; channel < 3; ++channel)
            {
                require(no_fog[pixel * 4 + channel] == 0, "zero-extinction display background is not black");
                if (baseline[pixel * 4 + channel] > 4) ++lit_fog;
            }
    require(lit_fog > 1000, "startup view contains no measurable illuminated fog");
    pulse(&vr::InputState::reset_fog_optics);

    const auto density = renderer.read_density_volume();
    pulse(&vr::InputState::density_frequency_key);
    require(renderer.read_density_volume() != density, "frequency control did not regenerate density");
    pulse(&vr::InputState::density_frequency_key);
    pulse(&vr::InputState::density_frequency_key);
    const auto uniform_density = renderer.read_density_volume();
    require(std::all_of(uniform_density.begin(), uniform_density.end(),
        [](float value) { return value == 1; }), "uniform mode did not upload constant density1");
    const auto uniform_display = renderer.read_presented_color();
    require(uniform_display != baseline, "uniform mode did not change fog rendering");
    vr::InputState held_uniform;
    held_uniform.density_frequency_key = true;
    renderer.render(held_uniform);
    require(renderer.read_presented_color() == uniform_display, "held F skipped uniform mode");
    pulse(&vr::InputState::density_slice_key);
    const auto uniform_slice = renderer.read_presented_color();
    require(std::all_of(uniform_slice.begin(), uniform_slice.end(),
        [](std::uint8_t value) { return value == 255; }), "uniform N slice must be solid white");
    pulse(&vr::InputState::density_slice_key);
    pulse(&vr::InputState::density_octaves_key);
    require(renderer.read_density_volume() == uniform_density &&
        renderer.read_presented_color() == uniform_display, "octaves changed uniform fog");
    pulse(&vr::InputState::density_octaves_key);
    pulse(&vr::InputState::fog_animation_key);
    vr::InputState uniform_elapsed;
    uniform_elapsed.delta_seconds = 0.5f;
    renderer.render(uniform_elapsed);
    require(renderer.read_presented_color() == uniform_display, "drift changed uniform fog");
    pulse(&vr::InputState::reset_fog_animation);
    pulse(&vr::InputState::reset_fog_optics);
    require(renderer.read_density_volume() == uniform_density,
        "F5 reset the density mode instead of only optics");
    pulse(&vr::InputState::density_frequency_key);
    require(renderer.read_density_volume() == density, "frequency cycle did not restore density");
    require(renderer.read_presented_color() == baseline, "leaving uniform mode did not restore startup fog");
    pulse(&vr::InputState::density_octaves_key);
    require(renderer.read_density_volume() != density, "octave control did not regenerate density");
    pulse(&vr::InputState::density_octaves_key);
    pulse(&vr::InputState::density_slice_key);
    const auto slice = renderer.read_presented_color();
    pulse(&vr::InputState::density_slice_next);
    require(renderer.read_presented_color() != slice, "slice selection did not advance");
    pulse(&vr::InputState::density_slice_previous);
    require(renderer.read_presented_color() == slice, "slice selection did not return");
    pulse(&vr::InputState::density_slice_key);
    pulse(&vr::InputState::fog_animation_key);
    vr::InputState elapsed;
    elapsed.delta_seconds = 0.5f;
    renderer.render(elapsed);
    require(renderer.read_presented_color() != baseline, "fog animation did not advance");
    pulse(&vr::InputState::reset_fog_animation);
    require(renderer.read_presented_color() == baseline, "animation reset did not restore image");

    for (const auto key : {&vr::InputState::light_right, &vr::InputState::light_dimmer,
             &vr::InputState::ambient_brighter, &vr::InputState::point_light_key,
             &vr::InputState::spot_light_key, &vr::InputState::exposure_up, &vr::InputState::forward})
    {
        renderer.render({});
        vr::InputState input;
        input.delta_seconds = 0.1f;
        input.*key = true;
        renderer.render(input);
        require(renderer.read_presented_color() != baseline, "scene/light/exposure control has no effect");
        if (key == &vr::InputState::point_light_key || key == &vr::InputState::spot_light_key) pulse(key);
        vr::InputState reset;
        reset.reset_camera = reset.reset_light = reset.reset_ambient = reset.reset_exposure = true;
        renderer.render(reset);
        require(renderer.read_presented_color() == baseline, "scene controls did not reset to preset");
    }
    pulse(&vr::InputState::culling_key);
    pulse(&vr::InputState::culling_key);
    require(renderer.read_presented_color() == baseline, "culling toggle did not restore image");
    renderer.resize(0, 0);
    renderer.render({});
    renderer.resize(800, 450);
    renderer.render({});
    check_black_background(renderer);
    pulse(&vr::InputState::camera_depth_preview_key);
    const auto resized_depth = renderer.read_camera_depth();
    const auto preview = renderer.read_presented_color();
    require(resized_depth.size() == 800 * 450, "resize did not replace depth target");
    for (std::size_t pixel = 0; pixel < resized_depth.size(); ++pixel)
        require(std::abs(int(preview[pixel * 4]) - std::lround(resized_depth[pixel] * 255)) <= 1,
            "resized depth preview uses stale resources");
    pulse(&vr::InputState::camera_depth_preview_key);
    const auto output = renderer.read_presented_color();
    // Actual GPU image for inspection, not a claim based on shader compilation.
    std::ofstream final_image("shafts-default.ppm", std::ios::binary);
    final_image << "P6\n800 450\n255\n";
    for (std::size_t pixel = 0; pixel < output.size(); pixel += 4)
        final_image.write(reinterpret_cast<const char*>(output.data() + pixel), 3);
    std::cout << "Shafts scene: black HDR/display background, fog, all debug modes, density/optics/animation, "
        "camera/light/output controls and resize passed.\n";
    std::cout << "Debug-layer validation: " << (renderer.validate_debug_layer() ? "passed" : "unavailable") << '\n';
}
