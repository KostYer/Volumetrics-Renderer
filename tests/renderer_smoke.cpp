#include "renderer/renderer.h"
#include "scene/startup_settings.h"
#include "fog_shadow_reference.h"
#include "shafts_scene_smoke.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>

static void check_local_fog(vr::Renderer& renderer)
{
    vr::InputState isolate;
    isolate.edits.intensity = 0.0f;
    renderer.render(isolate);
    const auto dark = renderer.read_volumetrics();
    vr::InputState point;
    point.point_light_key = true;
    renderer.render(point);
    const auto glow = renderer.read_volumetrics();
    if (glow.empty() || glow.size() != dark.size())
        throw std::runtime_error("Missing point fog target.");
    std::size_t lit = 0;
    bool has_fog = false;
    for (std::size_t i = 0; i < glow.size(); i += 4)
    {
        has_fog |= dark[i + 3] < 0.99f;
        if (glow[i + 3] != dark[i + 3] || !std::isfinite(glow[i]) || glow[i] < 0)
            throw std::runtime_error("Invalid point scattering or transmission.");
        if (glow[i] > 0.00001f)
        {
            if (!(glow[i] > glow[i + 1] && glow[i + 1] > glow[i + 2]))
                throw std::runtime_error("Expected warm point scattering.");
            ++lit;
        }
    }
    if (has_fog && !lit) throw std::runtime_error("Point light did not illuminate fog.");
    std::cout << "Point fog: " << lit << " lit pixels.\n";
    vr::InputState shafts;
    shafts.toggle_additive_shafts = true;
    shafts.edits.shaft_gain = 0.0f;
    renderer.render(shafts);
    if (renderer.read_volumetrics() != glow)
        throw std::runtime_error("Shaft mode or gain affected isolated point fog.");
    renderer.render({});
    point.toggle_additive_shafts = true;
    point.edits.shaft_gain = 1.0f;
    renderer.render(point);
    if (renderer.read_volumetrics() != dark)
        throw std::runtime_error("Disabling point light did not restore fog.");
    vr::InputState spot;
    spot.spot_light_key = true;
    renderer.render(spot);
    const auto beam = renderer.read_volumetrics();
    if (beam.size() != dark.size()) throw std::runtime_error("Missing spot fog target.");
    std::size_t illuminated = 0;
    std::size_t unlit = 0;
    for (std::size_t i = 0; i < beam.size(); i += 4)
    {
        if (beam[i + 3] != dark[i + 3] || !std::isfinite(beam[i]) || beam[i] < 0)
            throw std::runtime_error("Invalid spotlight scattering or transmission.");
        illuminated += beam[i] > dark[i] + 0.00001f;
        unlit += dark[i + 3] < 0.99f && beam[i] == dark[i];
    }
    if (has_fog && (!illuminated || !unlit))
        throw std::runtime_error("Expected both lit and unlit fog in the spotlight view.");
    std::cout << "Spot fog: " << illuminated << " lit, " << unlit << " unlit fog pixels.\n";
    renderer.render(shafts);
    if (renderer.read_volumetrics() != beam)
        throw std::runtime_error("Shaft mode or gain affected isolated spotlight fog.");
    renderer.render({});
    spot.toggle_additive_shafts = true;
    spot.edits.shaft_gain = 1.0f;
    renderer.render(spot);
    if (renderer.read_volumetrics() != dark)
        throw std::runtime_error("Disabling spotlight did not restore fog.");
    vr::InputState reset;
    reset.reset_light = true;
    renderer.render(reset);
}

static void check_orbit(vr::Renderer& renderer)
{
    renderer.resize(800, 450);
    renderer.render({});
    const auto depth = renderer.read_camera_depth();
    // Check the authored background before compositing: fog can reach the top-left pixel.
    const auto background = renderer.read_scene_color();
    const auto initial_fog = renderer.read_volumetrics();
    vr::InputState bypass;
    bypass.bypass_orbit_shadows = true;
    renderer.render(bypass);
    const auto reference = renderer.read_volumetrics();
    // Startup camera: scan the clear horizontal span between the sphere and the ring.
    for (int sign : {-1, 1})
        for (int offset = 30; offset <= 100; ++offset)
        {
            const auto pixel = 225 * 800 + 400 + sign * offset;
            if (depth.at(pixel) == 1.0f && !(reference.at(4 * pixel) > 0.01f))
                throw std::runtime_error("Gap in Orbit scattering between sphere and ring.");
        }
    if (!renderer.panel_values().point) throw std::runtime_error("Expected Orbit point light.");
    if (background.at(0) || background.at(1) || background.at(2))
        throw std::runtime_error("Expected black Orbit background before fog.");

    vr::InputState step;
    step.delta_seconds = 1.0f;
    renderer.render(step);
    const auto moved = renderer.read_camera_depth();
    constexpr std::size_t center = 225 * 800 + 400;
    if (depth == moved || depth.at(center) >= 1 || depth.at(center) != moved.at(center))
        throw std::runtime_error("Expected moving blocks around a fixed sphere.");
    const auto lit = renderer.read_scene_color();
    const auto glow = renderer.read_volumetrics();
    vr::InputState toggle;
    toggle.point_light_key = true;
    renderer.render(toggle);
    const auto dark = renderer.read_scene_color();
    const auto unlit = renderer.read_volumetrics();
    constexpr std::size_t top_right = (800 - 1) * 4; // Outside the tilted disk at startup.
    if (glow.size() != moved.size() * 4 || unlit.size() != glow.size() ||
        glow.at(top_right) || glow.at(top_right+1) || glow.at(top_right+2) || glow.at(top_right+3) != 1.0f)
        throw std::runtime_error("Expected bounded Orbit fog.");
    std::size_t halo = 0;
    for (std::size_t i = 0; i < glow.size(); i += 4)
    {
        if (unlit[i] || unlit[i+1] || unlit[i+2] || glow[i+3] != unlit[i+3])
            throw std::runtime_error("P must remove scattering without changing transmission.");
        if (moved[i/4] == 1.0f && glow[i+3] < 1.0f && glow[i] > 0.01f &&
            glow[i] > glow[i+1] && glow[i+1] > glow[i+2]) ++halo;
    }
    if (!halo) throw std::runtime_error("Missing warm scattering against empty space.");
    std::size_t shadowed = 0;
    std::size_t moving_shafts = 0;
    for (std::size_t i = 0; i < moved.size(); ++i)
    {
        const auto j = 4*i;
        if (initial_fog.at(j+3) != reference.at(j+3) || initial_fog[j] > reference[j] + 0.0001f)
            throw std::runtime_error("Shadowing must only remove light, not change transmission.");
        if (depth[i] != 1 || moved[i] != 1 || initial_fog[j+3] >= 1) continue;
        if (reference[j] - initial_fog[j] > 0.01f) ++shadowed;
        if (std::abs(glow[j] - initial_fog[j]) > 0.01f) ++moving_shafts;
    }
    std::cout << "Orbit: " << shadowed << " shadowed fog pixels, " << moving_shafts << " moving.\n";
    if (shadowed < 100 || moving_shafts < 100) throw std::runtime_error("Missing moving Orbit fog shadows.");
    vr::InputState no_fill;
    no_fill.edits.ambient = 0.0f;
    renderer.render(no_fill);
    const auto emission_only = renderer.read_scene_color();
    // Sample across the visible disk, including off-axis normals. Allow FP16 rounding.
    constexpr float expected[] = {22.2222f, 19.7778f, 16.8889f};
    for (int offset : {-16, 0, 16})
        for (int channel = 0; channel < 3; ++channel)
        {
            const auto i = (center + offset) * 4 + channel;
            if (lit.at(i) != dark.at(i) || dark.at(i) != emission_only.at(i) ||
                std::abs(emission_only.at(i) - expected[channel]) > 0.02f)
                throw std::runtime_error("Orbit emission must match authored HDR RGB without lighting.");
        }
    // Changed depth identifies moving blocks independently of their color. Check before fog.
    std::size_t highlighted_pixels = 0;
    for (std::size_t pixel = 0; pixel < moved.size(); ++pixel)
    {
        if (moved[pixel] == 1.0f || moved[pixel] == depth[pixel]) continue;
        for (int channel = 0; channel < 3; ++channel)
        {
            const auto i = 4 * pixel + channel;
            if (!(lit.at(i) >= 0 && lit.at(i) <= 1) || dark.at(i) != 0 || emission_only.at(i) != 0)
                throw std::runtime_error("Orbit block highlights must be bounded and vanish without the star light.");
        }
        if (lit.at(4 * pixel) > 0.1f) ++highlighted_pixels;
    }
    if (!highlighted_pixels) throw std::runtime_error("Missing Orbit block highlights.");
    std::cout << "Orbit: " << highlighted_pixels << " highlighted pixels, fixed sphere, " << halo << " warm fog background pixels.\n";
    std::cout << "Debug-layer validation: " << (renderer.validate_debug_layer() ? "passed" : "unavailable") << '\n';
}

int main()
{
    const HINSTANCE instance = GetModuleHandle(nullptr);
    WNDCLASSA window_class{};
    window_class.lpfnWndProc = DefWindowProcA;
    window_class.hInstance = instance;
    window_class.lpszClassName = "VolumetricsRendererSmoke";
    if (RegisterClassA(&window_class) == 0) return 1;
    HWND window = CreateWindowExA(0, window_class.lpszClassName, "Renderer smoke test",
        WS_OVERLAPPEDWINDOW, 0, 0, 960, 540, nullptr, nullptr, instance, nullptr);
    if (window == nullptr) return 1;
    int result = 0;
    try
    {
        vr::Renderer renderer;
        renderer.initialize(window);
        std::wstring runtime_executable(32768, L'\0');
        const DWORD runtime_length = GetModuleFileNameW(nullptr, runtime_executable.data(),
            static_cast<DWORD>(runtime_executable.size()));
        if (!runtime_length || runtime_length >= runtime_executable.size())
            throw std::runtime_error("Cannot locate GPU-test scene settings.");
        runtime_executable.resize(runtime_length);
        const auto scene_file = vr::resolve_startup_scene(std::filesystem::path(runtime_executable).parent_path()).filename();
        if (scene_file == "scene_4.glb")
            check_orbit(renderer);
        else if (renderer.panel_values().global_fog)
        {
            renderer.render_first_frame();
            const auto fog = renderer.read_volumetrics();
            if (fog.empty() || renderer.panel_values().fog_depth_available)
                throw std::runtime_error("Missing global fog or stale box controls.");
            bool lit = false;
            for (std::size_t i = 0; i < fog.size(); i += 4)
            {
                if (!std::isfinite(fog[i]) || !(fog[i+3] >= 0 && fog[i+3] <= 1))
                    throw std::runtime_error("Invalid global scattering or transmission.");
                lit |= fog[i] > 0.001f && fog[i+3] < 1;
            }
            if (!lit && scene_file == "scene_6.glb")
                throw std::runtime_error("No courtyard scattering.");

            if (scene_file == "scene_1.glb")
            {
                const auto initial_depth = renderer.read_camera_depth();
                const auto initial_shadow = renderer.read_shadow_depth();
                vr::InputState wind{};
                wind.delta_seconds = 0.75f;
                renderer.render(wind);
                const auto moved_depth = renderer.read_camera_depth();
                const auto moved_shadow = renderer.read_shadow_depth();
                if (initial_depth == moved_depth || initial_shadow == moved_shadow)
                    throw std::runtime_error("Expected foliage motion in both camera and shadow depth.");
                renderer.render({});
                if (renderer.read_camera_depth() != moved_depth || renderer.read_shadow_depth() != moved_shadow)
                    throw std::runtime_error("Foliage moved without elapsed time.");
            }

            // Odd dimensions put the central sample exactly on the forward axis.
            renderer.resize(641, 361);
            vr::InputState clip{};
            clip.edits.extinction = 0.2f;
            clip.edits.far_plane = 1.0f;
            clip.density_frequency_key = clip.fog_animation_key = true;
            renderer.render(clip);
            const auto depth = renderer.read_camera_depth();
            const auto clipped = renderer.read_volumetrics();
            constexpr std::size_t center = 180 * 641 + 320;
            if (renderer.panel_values().frequency || renderer.panel_values().animation)
                throw std::runtime_error("Uniform fog accepted density changes.");
            if (scene_file == "scene_6.glb" && depth.at(center) != 1)
                throw std::runtime_error("Expected clear courtyard center at one unit.");
            if (depth.at(center) == 1 && !(std::abs(clipped.at(4*center+3) - std::exp(-0.2f)) < 0.001f))
                throw std::runtime_error("Uniform transmission did not match Beer-Lambert.");
            renderer.validate_debug_layer();
        }
        else if (scene_file == "scene_5.glb")
        {
            renderer.render_first_frame();
            const auto fog = renderer.read_volumetrics();
            std::size_t lit = 0;
            for (std::size_t i = 0; i < fog.size(); i += 4)
                lit += fog[i] > 0.001f && fog[i + 3] < 0.5f;
            if (lit == 0)
                throw std::runtime_error("Expected visible scattering through the wide fog box.");
            const auto brightness = [&]() {
                const auto pixels = renderer.read_presented_color();
                double sum = 0;
                for (std::size_t i = 0; i < pixels.size(); i += 4)
                    sum += pixels[i] + pixels[i + 1] + pixels[i + 2];
                return sum / (3 * (pixels.size() / 4));
            };
            const double startup = brightness();
            vr::InputState depth_toggle{};
            depth_toggle.toggle_double_fog_depth = true;
            if (!renderer.panel_values().fog_depth_available || renderer.panel_values().double_fog_depth)
                throw std::runtime_error("Expected Scene 5 to start at original fog depth.");
            renderer.render(depth_toggle);
            const auto deeper = renderer.read_volumetrics();
            std::size_t darker = 0;
            for (std::size_t i = 3; i < fog.size(); i += 4)
                darker += deeper[i] < fog[i];
            if (!renderer.panel_values().double_fog_depth || darker == 0)
                throw std::runtime_error("Doubling fog depth did not reduce transmission.");
            renderer.render(depth_toggle);
            if (renderer.panel_values().double_fog_depth || renderer.read_volumetrics() != fog)
                throw std::runtime_error("Original fog depth was not restored.");
            vr::InputState edit;
            edit.edits.extinction = 0;
            renderer.render(edit);
            const double clear = brightness();
            edit.edits.extinction = 0.08f;
            edit.edits.azimuth = -90.0f;
            edit.edits.intensity = 1.0f;
            edit.edits.far_plane = 100.0f;
            renderer.render(edit);
            const double previous = brightness();
            std::cout << "Mean display RGB: startup " << startup << ", no fog " << clear
                      << ", previous settings " << previous << '\n';
            if (!(startup > previous)) throw std::runtime_error("Simple shafts preset did not brighten the view.");
            edit = {};
            edit.reset_light = edit.reset_fog_optics = true;
            edit.edits.far_plane = 1.0f;
            renderer.render(edit);
            const auto depth = renderer.read_camera_depth();
            const auto clipped = renderer.read_volumetrics();
            for (std::size_t i = 0; i < depth.size(); ++i)
                if (depth[i] != 1 || clipped[4*i + 3] != 1)
                    throw std::runtime_error("Far clip left distant geometry or fog visible.");
            edit = {};
            edit.edits.far_plane = 10000.0f;
            renderer.render(edit);
            if (renderer.panel_values().far_plane != 10000 || renderer.read_camera_depth() == depth)
                throw std::runtime_error("Extending far clip did not restore geometry.");
            edit = {};
            edit.reset_camera = true;
            renderer.render(edit);
            if (renderer.panel_values().far_plane != 500 || renderer.read_volumetrics() != fog)
                throw std::runtime_error("Scene 5 resets did not restore the startup view.");
        }
        else
        {
        const auto initial = renderer.panel_values();
        if (initial.additive_shafts) throw std::runtime_error("Expected original fog at startup.");
        check_local_fog(renderer);
        vr::InputState toggle_shafts;
        toggle_shafts.toggle_additive_shafts = true;
        renderer.render(toggle_shafts);
        renderer.render({});
        auto expected_shafts = initial;
        expected_shafts.additive_shafts = true;
        if (!(renderer.panel_values() == expected_shafts) ||
            renderer.diagnostic_frame_constants().additive_shafts_enabled != 1u)
            throw std::runtime_error("Additive shafts mode did not persist independently.");
        const auto baseline = renderer.read_volumetrics();
        const auto surfaces = renderer.read_scene_color();
        vr::InputState style;
        style.edits.shaft_warmth = 1.0f;
        style.edits.shaft_gain = 2.0f;
        renderer.render(style);
        const auto warm = renderer.read_volumetrics();
        if (initial.shaft_warmth != 0 || initial.shaft_gain != 1 || warm.size() != baseline.size() ||
            renderer.read_scene_color() != surfaces || renderer.panel_values().shaft_gain != 2 ||
            renderer.panel_values().shaft_warmth != 1)
            throw std::runtime_error("Shaft style affected surfaces or panel state.");
        constexpr float scale[] = {3.30f, 1.56f, 0.64f};
        std::size_t lit_pixels = 0;
        for (std::size_t i = 0; i < baseline.size(); i += 4)
        {
            if (warm[i + 3] != baseline[i + 3])
                throw std::runtime_error("Shaft style affected transmission.");
            lit_pixels += baseline[i] > 0.001f;
            for (std::size_t c = 0; c < 3; ++c)
            {
                const float expected = baseline[i + c] * scale[c];
                // Both readbacks are rounded to half precision.
                if (!(std::abs(warm[i + c] - expected) <= 0.002f * expected + 0.0000003f))
                    throw std::runtime_error("Incorrect shaft tint or gain.");
            }
        }
        std::cout << "Shaft style: " << lit_pixels << " lit pixels checked.\n";
        renderer.render(toggle_shafts);
        const auto original_fog = renderer.read_volumetrics();
        style.edits.shaft_warmth = 0.0f;
        style.edits.shaft_gain = 1.0f;
        renderer.render(style);
        if (renderer.read_volumetrics() != original_fog)
            throw std::runtime_error("Shaft style leaked into original fog.");
        renderer.render(toggle_shafts);
        vr::InputState soften;
        soften.edits.shaft_softness = 7.0f;
        renderer.render(soften);
        const auto filtered = renderer.read_volumetrics();
        if (initial.shaft_softness != 0 || renderer.panel_values().shaft_softness != 7 ||
            renderer.diagnostic_frame_constants().shaft_softness != 7 ||
            filtered.size() != baseline.size() || renderer.read_scene_color() != surfaces)
            throw std::runtime_error("Shaft softness binding or scene isolation failed.");
        std::size_t changed_pixels = 0;
        for (std::size_t i = 0; i < filtered.size(); i += 4)
        {
            if (filtered[i + 3] != baseline[i + 3])
                throw std::runtime_error("Shaft softness affected transmission.");
            changed_pixels += filtered[i] != baseline[i];
        }
        std::cout << "Shaft red channel changed at " << changed_pixels << " pixels.\n";
        soften.edits.shaft_softness = 0.0f;
        renderer.render(soften);
        if (renderer.read_volumetrics() != baseline)
            throw std::runtime_error("Zero softness did not restore shaft lighting.");
        vr::InputState adaptive;
        adaptive.toggle_adaptive_shafts = true;
        adaptive.edits.gain = 0.0f;
        renderer.render(adaptive);
        const auto volume = renderer.read_volumetrics();
        if (volume.empty() || volume.size() != renderer.read_scene_color().size() ||
            renderer.diagnostic_frame_constants().adaptive_shafts_enabled != 1u)
            throw std::runtime_error("Missing full-resolution adaptive shaft target.");
        bool attenuated = false;
        for (std::size_t i = 0; i < volume.size(); i += 4)
        {
            const float transmission = volume[i + 3];
            if (volume[i] != 0 || volume[i + 1] != 0 || volume[i + 2] != 0 ||
                !(transmission >= 0 && transmission <= 1))
                throw std::runtime_error("Invalid zero-gain light or transmission in volumetric target.");
            attenuated |= transmission < 1;
        }
        const auto zero_gain = renderer.read_presented_color();
        adaptive.edits.extinction = 0.0f;
        renderer.render(adaptive); // Fixed steps, no extinction: same undimmed scene.
        if (renderer.read_presented_color() != zero_gain)
            throw std::runtime_error("Additive composition attenuated the scene at zero gain.");
        vr::InputState restore_optics;
        restore_optics.reset_fog_optics = true;
        renderer.render(restore_optics);
        renderer.render(toggle_shafts);
        if (!(renderer.panel_values() == initial) ||
            renderer.diagnostic_frame_constants().additive_shafts_enabled != 0u)
            throw std::runtime_error("Original fog mode was not restored.");
        vr::InputState panel;
        panel.edits.gain = 4.0f;
        panel.edits.phase = 0.25f;
        panel.edits.exposure = 2.0f;
        panel.edits.intensity = 0.5f;
        panel.edits.azimuth = 45.0f;
        panel.edits.elevation = 15.0f;
        renderer.render(panel);
        const auto edited = renderer.panel_values();
        if (edited.gain != 4 || edited.phase != 0.25f || edited.exposure != 2 ||
            std::abs(edited.azimuth - 45) > 0.001f || std::abs(edited.elevation - 15) > 0.001f ||
            renderer.diagnostic_frame_constants().fog_direct_light[3] != 2.0f)
            throw std::runtime_error("Panel edits did not reach the frame settings.");
        vr::InputState shortcut;
        shortcut.fog_light_up = true;
        shortcut.delta_seconds = 0.25f;
        renderer.render(shortcut);
        if (renderer.panel_values().gain != 7.0f) throw std::runtime_error("F9 ignored panel gain.");
        vr::InputState panel_reset;
        panel_reset.reset_light = panel_reset.reset_exposure = panel_reset.reset_fog_optics = true;
        renderer.render(panel_reset);
        if (!(renderer.panel_values() == initial)) throw std::runtime_error("Panel reset mismatch.");
        const auto uniform_start = renderer.read_density_volume();
        if (initial.frequency != 0 || uniform_start.empty() ||
            !std::all_of(uniform_start.begin(), uniform_start.end(), [](float v) { return v == 1.0f; }))
            throw std::runtime_error("Expected uniform density at startup.");
        // Both scene reference paths below use the seeded Noise 4 baseline.
        vr::InputState select_noise;
        select_noise.density_frequency_key = true;
        renderer.render(select_noise);
        renderer.render({});
        if (renderer.panel_values().frequency != 4) throw std::runtime_error("F did not select Noise 4.");
        if ((scene_file == "scene_1.glb" || scene_file == "scene_2.glb") && !attenuated)
            throw std::runtime_error("Additive shafts lost actual transmission in the volumetric target.");
        if (scene_file == "scene_2.glb")
            check_shafts_scene(renderer);
        else
        {
        // Exact 3D readback exercises upload row padding, every Z slice and R32_FLOAT data.
        if (renderer.read_density_volume() != vr::generate_density_volume())
            throw std::runtime_error("Density GPU texture differs from the seeded CPU volume.");
        renderer.render_first_frame();
        const auto initial_color = renderer.read_scene_color();
        const auto initial_camera_depth = renderer.read_camera_depth();
        const auto initial_encoded_display = renderer.read_presented_color();
        auto density_values = vr::generate_density_volume();
        // CPU trilinear reconstruction of the stored scalar field, including
        // half-texel positioning and wrapped edges. No GPU sampling/readback is
        // used to derive the expected transmission.
        const auto sample_density = [&](double u, double v, double w)
        {
            constexpr int size = vr::density_texture_size;
            const double x = (u - std::floor(u)) * size - 0.5;
            const double y = (v - std::floor(v)) * size - 0.5;
            const double z = (w - std::floor(w)) * size - 0.5;
            const int ix = int(std::floor(x)), iy = int(std::floor(y)), iz = int(std::floor(z));
            const int x0 = (ix + size) % size, y0 = (iy + size) % size, z0 = (iz + size) % size;
            const int x1 = (x0 + 1) % size, y1 = (y0 + 1) % size, z1 = (z0 + 1) % size;
            const double fx = x - ix, fy = y - iy, fz = z - iz;
            const float* values = density_values.data();
            const auto row = [&](int iy, int iz)
            {
                const int offset = (iz * size + iy) * size;
                return values[offset + x0] * (1 - fx) + values[offset + x1] * fx;
            };
            const double low = row(y0, z0) * (1 - fy) + row(y1, z0) * fy;
            const double high = row(y0, z1) * (1 - fy) + row(y1, z1) * fy;
            return low * (1 - fz) + high * fz;
        };
        // Reference the selected stored Z plane directly, independently of the
        // shader's normalized Z formula. Bilinear XY filtering uses clamp edges.
        const auto check_density_slice = [&](const std::vector<std::uint8_t>& pixels,
                                              UINT slice, UINT width, UINT height)
        {
            constexpr UINT size = vr::density_texture_size;
            if (pixels.size() != std::size_t(width) * height * 4)
                throw std::runtime_error("Density preview dimensions mismatch.");
            for (UINT y = 0; y < height; ++y)
            for (UINT x = 0; x < width; ++x)
            {
                const double tx = std::clamp((x + 0.5) * size / width - 0.5, 0.0, double(size - 1));
                const double ty = std::clamp((y + 0.5) * size / height - 0.5, 0.0, double(size - 1));
                const auto x0 = static_cast<UINT>(tx), y0 = static_cast<UINT>(ty);
                const auto x1 = std::min(x0 + 1, size - 1), y1 = std::min(y0 + 1, size - 1);
                const auto voxel = [&](UINT vx, UINT vy) { return density_values[(slice * size + vy) * size + vx]; };
                const double top = std::lerp(double(voxel(x0, y0)), double(voxel(x1, y0)), tx - x0);
                const double bottom = std::lerp(double(voxel(x0, y1)), double(voxel(x1, y1)), tx - x0);
                const long expected = std::lround(std::lerp(top, bottom, ty - y0) * 255.0);
                const std::size_t offset = (std::size_t(y) * width + x) * 4;
                for (UINT channel = 0; channel < 3; ++channel)
                    if (std::abs(long(pixels[offset + channel]) - expected) > 1)
                        throw std::runtime_error("Density slice sampling mismatch at slice " + std::to_string(slice));
                if (pixels[offset + 3] != 255)
                    throw std::runtime_error("Density preview alpha must be one.");
            }
        };
        RECT density_client{};
        GetClientRect(window, &density_client);
        const UINT density_width = density_client.right, density_height = density_client.bottom;
        vr::InputState density_preview;
        density_preview.density_slice_key = true;
        renderer.render(density_preview);
        const auto initial_slice_display = renderer.read_presented_color();
        check_density_slice(initial_slice_display, 16, density_width, density_height);
        if (initial_slice_display == initial_encoded_display || renderer.read_scene_color() != initial_color ||
            renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Density preview routing changed scene targets or failed to select its output.");
        renderer.render(density_preview); // Holding N must not toggle back.
        if (renderer.read_presented_color() != initial_slice_display)
            throw std::runtime_error("Held density preview toggle changed output.");
        vr::InputState frequency_key;
        frequency_key.density_frequency_key = true;
        std::vector<std::vector<std::uint8_t>> frequency_slices;
        for (float frequency : {8.0f, 2.0f, 0.0f, 4.0f})
        {
            renderer.render({});
            renderer.render(frequency_key);
            density_values = frequency == 0
                ? std::vector<float>(std::size_t(vr::density_texture_size) * vr::density_texture_size *
                    vr::density_texture_size, 1.0f)
                : vr::generate_density_volume(vr::density_noise_seed, frequency);
            if (renderer.read_density_volume() != density_values)
                throw std::runtime_error("Frequency change did not replace GPU density.");
            auto pixels = renderer.read_presented_color();
            check_density_slice(pixels, 16, density_width, density_height);
            frequency_slices.push_back(pixels);
            renderer.render(frequency_key);
            if (renderer.read_presented_color() != pixels)
                throw std::runtime_error("Held frequency key repeated.");
            if (renderer.read_scene_color() != initial_color || renderer.read_camera_depth() != initial_camera_depth)
                throw std::runtime_error("Frequency change altered scene color/depth targets.");
        }
        if (frequency_slices[0] == frequency_slices[1] || frequency_slices[3] != initial_slice_display ||
            !std::all_of(frequency_slices[2].begin(), frequency_slices[2].end(),
                [](std::uint8_t value) { return value == 255; }))
            throw std::runtime_error("Frequency selection or exact restoration failed.");
        vr::InputState octaves_key;
        octaves_key.density_octaves_key = true;
        renderer.render({});
        renderer.render(octaves_key);
        density_values = vr::generate_density_volume(vr::density_noise_seed, 4.0f, 2);
        const auto two_octave_slice = renderer.read_presented_color();
        check_density_slice(two_octave_slice, 16, density_width, density_height);
        if (renderer.read_density_volume() != density_values || two_octave_slice == initial_slice_display)
            throw std::runtime_error("Octave control did not replace the density field.");
        renderer.render(octaves_key);
        if (renderer.read_presented_color() != two_octave_slice)
            throw std::runtime_error("Held octave key repeated.");
        for (float frequency : {8.0f, 2.0f, 0.0f, 4.0f})
        {
            renderer.render({});
            renderer.render(frequency_key);
            density_values = frequency == 0
                ? std::vector<float>(std::size_t(vr::density_texture_size) * vr::density_texture_size *
                    vr::density_texture_size, 1.0f)
                : vr::generate_density_volume(vr::density_noise_seed, frequency, 2);
            if (renderer.read_density_volume() != density_values)
                throw std::runtime_error("Frequency control lost the selected octave count.");
            check_density_slice(renderer.read_presented_color(), 16, density_width, density_height);
        }
        renderer.render({});
        renderer.render(octaves_key);
        density_values = vr::generate_density_volume();
        if (renderer.read_density_volume() != density_values ||
            renderer.read_presented_color() != initial_slice_display ||
            renderer.read_scene_color() != initial_color || renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Octave cycle restoration or scene target preservation failed.");
        vr::InputState next_slice, previous_slice;
        next_slice.density_slice_next = true;
        previous_slice.density_slice_previous = true;
        renderer.render(next_slice);
        const auto next_slice_display = renderer.read_presented_color();
        check_density_slice(next_slice_display, 17, density_width, density_height);
        if (next_slice_display == initial_slice_display)
            throw std::runtime_error("Neighboring density slices unexpectedly identical.");
        renderer.render(next_slice);
        if (renderer.read_presented_color() != next_slice_display)
            throw std::runtime_error("Held slice key skipped multiple layers.");
        renderer.render(previous_slice);
        if (renderer.read_presented_color() != initial_slice_display)
            throw std::runtime_error("Returning to density slice did not reproduce it.");
        for (UINT step = 0; step < 18; ++step)
        {
            renderer.render({});
            renderer.render(previous_slice);
        }
        check_density_slice(renderer.read_presented_color(), 0, density_width, density_height);
        for (UINT step = 0; step < 34; ++step)
        {
            renderer.render({});
            renderer.render(next_slice);
        }
        check_density_slice(renderer.read_presented_color(), 31, density_width, density_height);
        for (UINT step = 0; step < 15; ++step)
        {
            renderer.render({});
            renderer.render(previous_slice);
        }
        if (renderer.read_presented_color() != initial_slice_display)
            throw std::runtime_error("Slice endpoint traversal changed the density pattern.");
        vr::InputState unrelated;
        unrelated.delta_seconds = 0.5f;
        unrelated.right = unrelated.light_left = unrelated.light_dimmer = unrelated.exposure_up = true;
        unrelated.shadow_preview_key = unrelated.camera_depth_preview_key = unrelated.hdr_debug_key = true;
        unrelated.ray_preview_key = unrelated.fog_interval_preview_key = unrelated.desaturation_key = true;
        unrelated.tone_mapping_key = unrelated.display_encoding_key = true;
        renderer.render(unrelated);
        if (renderer.read_presented_color() != initial_slice_display)
            throw std::runtime_error("Scene controls or another diagnostic changed the density slice.");
        renderer.render({});
        unrelated.delta_seconds = 0;
        unrelated.reset_camera = unrelated.reset_light = unrelated.reset_exposure = true;
        renderer.render(unrelated); // Restore camera/light/exposure and every toggled mode.
        renderer.render({});
        renderer.render(density_preview);
        if (renderer.read_presented_color() != initial_encoded_display)
            throw std::runtime_error("Density preview failed to restore scene output.");
        for (float frequency : {8.0f, 2.0f, 0.0f, 4.0f})
        {
            renderer.render({});
            renderer.render(frequency_key);
            const auto output = renderer.read_presented_color();
            if ((output == initial_encoded_display) != (frequency == 4.0f))
                throw std::runtime_error("Fog composition frequency change/restoration failed.");
        }
        renderer.render({});
        renderer.render(octaves_key);
        const auto two_octave_fog = renderer.read_presented_color();
        if (two_octave_fog == initial_encoded_display || renderer.read_scene_color() != initial_color ||
            renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Octave change did not affect fog alone.");
        renderer.render({});
        renderer.render(octaves_key);
        if (renderer.read_presented_color() != initial_encoded_display)
            throw std::runtime_error("Single-octave fog was not restored exactly.");
        renderer.render({});
        std::vector<double> startup_transmittance(initial_camera_depth.size(), 1.0);
        std::vector<double> scattering_weights(initial_camera_depth.size(), 0.0);
        std::vector<double> startup_scattering_weights;
        const auto unorm_byte = [](float value)
        {
            return std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f);
        };
        const auto encode_srgb = [](float value)
        {
            const double x = std::clamp(static_cast<double>(value), 0.0, 1.0);
            return static_cast<float>(x <= 0.0031308 ? 12.92 * x
                : 1.055 * std::pow(x, 1.0 / 2.4) - 0.055);
        };
        const auto fog_source_reference = [](double directional_intensity = 1.0,
                                             double scattering_albedo = 0.9,
                                             double fog_light_multiplier = vr::default_fog_light_multiplier)
        {
            const vr::DirectionalLight light;
            // Use the learner's 3.1416 approximation for pi; independently
            // integrated transmission still determines the segment weighting.
            const double scattering_weight = directional_intensity * fog_light_multiplier * scattering_albedo /
                (4.0 * 3.1416);
            return std::array<double, 3>{light.color[0] * scattering_weight,
                light.color[1] * scattering_weight, light.color[2] * scattering_weight};
        };
        const auto compose_reference = [&](const std::vector<float>& source,
                                          const std::vector<double>& transmission,
                                          double directional_intensity = 1.0,
                                          double scattering_albedo = 0.9,
                                          double fog_light_multiplier = vr::default_fog_light_multiplier)
        {
            auto composed = source;
            const auto fog_rgb = fog_source_reference(directional_intensity, scattering_albedo, fog_light_multiplier);
            for (std::size_t pixel = 0; pixel < transmission.size(); ++pixel)
                for (std::size_t channel = 0; channel < 3; ++channel)
                    composed[pixel * 4 + channel] = static_cast<float>(
                        source[pixel * 4 + channel] * transmission[pixel] +
                        fog_rgb[channel] * (transmission[pixel] == 1.0 ? 0.0 : scattering_weights[pixel]));
            return composed;
        };
        // Integration checks for the shipped scene1 box and startup camera.
        // Distances below come directly from its authored world-space faces.
        std::wstring executable(32768, L'\0');
        const DWORD executable_length = GetModuleFileNameW(nullptr, executable.data(),
            static_cast<DWORD>(executable.size()));
        if (executable_length == 0 || executable_length >= executable.size())
            throw std::runtime_error("Cannot locate fog test scene settings.");
        executable.resize(executable_length);
        const auto scene_path = vr::resolve_startup_scene(std::filesystem::path(executable).parent_path());
        if (scene_path.filename() == "scene_1.glb")
        {
            auto defaults_path = scene_path;
            defaults_path.replace_extension(".ini");
            const auto defaults = vr::load_scene_defaults(defaults_path);
            if (!defaults.camera || std::abs(defaults.camera->position[0]) > 0.001f ||
                std::abs(defaults.camera->position[1] - 6.0f) > 0.001f ||
                std::abs(defaults.camera->position[2] - 25.0f) > 0.001f ||
                std::abs(defaults.camera->yaw_radians - 3.14159265f) > 0.001f ||
                std::abs(defaults.camera->pitch_radians) > 0.001f)
                throw std::runtime_error("Scene1 camera changed; update fog integration fixture expectations.");
            RECT client{};
            GetClientRect(window, &client);
            const std::size_t width = client.right - client.left;
            const std::size_t height = client.bottom - client.top;
            struct ShadowReferenceCache
            {
                std::array<float, 16> matrix;
                double camera_z, scroll_offset;
                FogShadowReference weights;
            };
            std::vector<ShadowReferenceCache> shadow_references;
            const auto shadow_weights = [&](double camera_z, double scroll_offset)
            {
                const auto frame = renderer.diagnostic_frame_constants();
                std::array<float, 16> matrix{};
                for (int row = 0; row < 4; ++row)
                    for (int column = 0; column < 4; ++column)
                        matrix[row * 4 + column] = frame.light_view_projection[row][column];
                for (const auto& cached : shadow_references)
                    if (cached.matrix == matrix && cached.camera_z == camera_z && cached.scroll_offset == scroll_offset)
                        return cached.weights;
                auto weights = fog_shadow_weights(renderer.read_camera_depth(), UINT(width), UINT(height),
                    camera_z, scroll_offset, density_values, renderer.read_shadow_depth(), frame);
                shadow_references.push_back({matrix, camera_z, scroll_offset, weights});
                return weights;
            };
            const auto export_fog_comparison = [&](const char* path,
                                                    const std::vector<std::uint8_t>& pixels)
            {
                std::ofstream image(path, std::ios::binary);
                image << "P6\n" << width << ' ' << height << "\n255\n";
                for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4)
                    image.write(reinterpret_cast<const char*>(pixels.data() + pixel), 3);
            };
            export_fog_comparison("fog-default.ppm", initial_encoded_display);
            // Independent forward-axis reference for the authored axis-aligned box.
            // Intersect unnormalized (-screenX, screenY, -1) rays in world space,
            // clip in camera-forward units, then convert the surviving length to metres.
            std::size_t clear_hits = 0, hidden_hits = 0, shortened_hits = 0, beyond_hits = 0;
            double minimum_mean_density = 1.0, maximum_mean_density = 0.0;
            const auto check_fog_image = [&](const std::vector<std::uint8_t>& pixels, double camera_z,
                                             double scroll_offset = 0.0)
            {
                const auto depths = renderer.read_camera_depth();
                std::vector<double> transmission(depths.size());
                const double half_height = std::tan(50.0 * 3.141592653589793 / 360.0);
                const double half_width = half_height * width / height;
                const float near_plane = 0.1f, far_plane = 100.0f;
                const float projection_a = far_plane / (far_plane - near_plane);
                const float projection_b = -projection_a * near_plane;
                const double lower[3] = {-26.382906, -2.496217, -31.696640};
                const double upper[3] = {26.382906, 14.535171, 21.069172};
                const double origin[3] = {0.0, 6.0, camera_z};
                for (std::size_t y = 0; y < height; ++y)
                for (std::size_t x = 0; x < width; ++x)
                {
                    const std::size_t index = y * width + x;
                    const double horizontal = (2.0 * (x + 0.5) / width - 1.0) * half_width;
                    const double vertical = (1.0 - 2.0 * (y + 0.5) / height) * half_height;
                    const double direction[3] = {-horizontal, vertical, -1.0};
                    double entry = 0.0, exit = 1e30;
                    for (int axis = 0; axis < 3; ++axis)
                    {
                        if (direction[axis] == 0.0)
                        {
                            if (origin[axis] < lower[axis] || origin[axis] > upper[axis]) exit = -1;
                            continue;
                        }
                        const double first = (lower[axis] - origin[axis]) / direction[axis];
                        const double second = (upper[axis] - origin[axis]) / direction[axis];
                        entry = std::max(entry, std::min(first, second));
                        exit = std::min(exit, std::max(first, second));
                    }
                    if (exit > entry)
                    {
                        if (depths[index] == 1.0f) ++clear_hits;
                        else
                        {
                            const double surface_forward = projection_b /
                                (static_cast<double>(depths[index]) - projection_a);
                            if (surface_forward <= entry) ++hidden_hits;
                            else if (surface_forward < exit) ++shortened_hits;
                            else ++beyond_hits;
                            exit = std::min(exit, surface_forward);
                        }
                    }
                    const double world_length = std::max(0.0, exit - entry) *
                        std::sqrt(1.0 + horizontal * horizontal + vertical * vertical);
                    double mean_density = 0.0;
                    double raw_mean_density = 0.0;
                    if (world_length > 0.0)
                    {
                        // Integrate in camera-forward coordinates, independently
                        // of the shader's normalized world ray and local matrix.
                        // Density uses world axes with a 40-unit cubic tile;
                        // box dimensions only determine the integration interval.
                        constexpr int samples = 64;
                        for (int sample = 0; sample < samples; ++sample)
                        {
                            const double forward = entry + (exit - entry) * (sample + 0.5) / samples;
                            const double wx = origin[0] + direction[0] * forward;
                            const double wy = origin[1] + direction[1] * forward;
                            const double wz = origin[2] + direction[2] * forward;
                            const double raw_density = sample_density(
                                wx / 40.0 - scroll_offset,
                                wy / 40.0,
                                wz / 40.0);
                            raw_mean_density += raw_density / samples;
                            // Threshold selects empty regions AFTER trilinear sampling.
                            // Piecewise reference: [0,.4] is empty; [.4,1] ramps to one.
                            const double shaped_density = raw_density <= 0.4 ? 0.0
                                : raw_density >= 1.0 ? 1.0 : (raw_density - 0.4) / 0.6;
                            mean_density += shaped_density / samples;
                        }
                        minimum_mean_density = std::min(minimum_mean_density, mean_density);
                        maximum_mean_density = std::max(maximum_mean_density, mean_density);
                    }
                    transmission[index] = std::exp(-0.08 * world_length * mean_density);
                    const double raw_transmission = std::exp(-0.08 * world_length * raw_mean_density);
                    if (transmission[index] + 1e-9 < raw_transmission ||
                        long(pixels[index * 4]) + 1 < std::lround(raw_transmission * 255))
                        throw std::runtime_error("Threshold shaping reduced transmission at fixed extinction.");
                    if (transmission[index] < std::exp(-0.08 * world_length) - 1e-9 ||
                        transmission[index] > 1.0)
                        throw std::runtime_error("Density0..1 must retain at least uniform-density1 transmission.");
                    const long expected = std::lround(transmission[index] * 255);
                    if (std::abs(static_cast<long>(pixels[index * 4]) - expected) > 1 ||
                        std::abs(static_cast<long>(pixels[index * 4 + 1]) - expected) > 1 ||
                        pixels[index * 4 + 3] != 255 ||
                        std::abs(static_cast<long>(pixels[index * 4 + 2]) - expected) > 1)
                        throw std::runtime_error("Fog transmittance mismatch at " + std::to_string(x) +
                            "," + std::to_string(y) + " camera Z=" + std::to_string(camera_z) +
                            " expected=" + std::to_string(expected) +
                            " actual=" + std::to_string(pixels[index * 4 + 2]));
                }
                // Check actual composition at every camera pose against the same
                // independent world-space reference, without using quantized I output.
                const auto reference = shadow_weights(camera_z, scroll_offset);
                scattering_weights = reference.scattering;
                std::size_t shadowed_rays = 0, illuminated_rays = 0, fog_attenuated_rays = 0;
                for (std::size_t pixel = 0; pixel < transmission.size(); ++pixel)
                {
                    const double unshadowed = 1.0 - transmission[pixel];
                    const double geometric = reference.geometry_only[pixel];
                    if (geometric < -1e-9 || geometric > unshadowed + 1e-6)
                        throw std::runtime_error("Geometric shadow weight escaped0..unshadowed scattering.");
                    if (scattering_weights[pixel] < -1e-9 || scattering_weights[pixel] > geometric + 1e-9)
                        throw std::runtime_error("Light-path fog increased the geometric scattering weight.");
                    shadowed_rays += unshadowed > 0.05 && geometric < unshadowed * 0.8;
                    illuminated_rays += unshadowed > 0.05 && geometric > unshadowed * 0.99;
                    fog_attenuated_rays += geometric - scattering_weights[pixel] > 0.01;
                }
                if (camera_z == 25.0 && scroll_offset == 0.0 &&
                    (shadowed_rays < 100 || illuminated_rays < 100))
                    throw std::runtime_error("Fog shadow fixture needs both occluded and illuminated rays.");
                std::cout << "Fog shadow rays: occluded=" << shadowed_rays << " lit=" << illuminated_rays << '\n';
                if (camera_z == 25.0 && scroll_offset == 0.0 && fog_attenuated_rays < 100)
                    throw std::runtime_error("Light-path fog fixture needs measurable incoming attenuation.");
                std::cout << "Fog light-path attenuated rays: " << fog_attenuated_rays << '\n';
                const auto source = renderer.read_scene_color();
                const auto composed = compose_reference(source, transmission);
                vr::InputState toggle;
                toggle.fog_interval_preview_key = true;
                renderer.render({});
                renderer.render(toggle);
                const auto output = renderer.read_presented_color();
                for (std::size_t channel = 0; channel < output.size(); ++channel)
                {
                    const float linear = composed[channel];
                    const float expected = channel % 4 == 3 ? linear
                        : encode_srgb(linear / (1.0f + linear));
                    if (std::abs(int(output[channel]) - unorm_byte(expected)) > 1)
                        throw std::runtime_error("Fog composition mismatch at camera Z=" +
                            std::to_string(camera_z) + " channel=" + std::to_string(channel));
                }
                if (renderer.read_scene_color() != source || renderer.read_camera_depth() != depths)
                    throw std::runtime_error("Fog composition modified source HDR/depth targets.");
                renderer.render({});
                renderer.render(toggle);
                return transmission;
            };
            vr::InputState fog_toggle;
            fog_toggle.fog_interval_preview_key = true;
            renderer.render(fog_toggle);
            const auto outside = renderer.read_presented_color();
            {
                std::ofstream preview("fog-transmittance.ppm", std::ios::binary);
                preview << "P6\n" << width << ' ' << height << "\n255\n";
                for (std::size_t pixel = 0; pixel < outside.size(); pixel += 4)
                    preview.write(reinterpret_cast<const char*>(outside.data() + pixel), 3);
            }
            startup_transmittance = check_fog_image(outside, 25.0);
            startup_scattering_weights = scattering_weights;
            for (std::size_t pixel = 0; pixel < outside.size(); pixel += 4)
            {
                if (outside[pixel] != outside[pixel + 1] ||
                    outside[pixel] != outside[pixel + 2] || outside[pixel + 3] != 255)
                    throw std::runtime_error("Fog preview did not bypass scene/display color processing.");
            }
            if (renderer.read_scene_color() != initial_color ||
                renderer.read_camera_depth() != initial_camera_depth)
                throw std::runtime_error("Fog preview modified scene targets.");
            renderer.render(fog_toggle);
            if (renderer.read_presented_color() != outside)
                throw std::runtime_error("Held I repeatedly toggled fog preview.");
            // Extinction changes transport, without changing stored density or scene targets.
            vr::InputState optics;
            optics.fog_extinction_down = true;
            optics.delta_seconds = 10.0f; // Clamp at zero, including an oversized time step.
            renderer.render(optics);
            const auto no_extinction = renderer.read_presented_color();
            if (std::any_of(no_extinction.begin(), no_extinction.end(),
                [](std::uint8_t value) { return value != 255; }))
                throw std::runtime_error("Zero extinction did not give full transmission.");
            // Save matching default-display views for appearance diagnosis.
            // Zero extinction removes both fog attenuation and added light.
            renderer.render(fog_toggle);
            const auto disabled_fog_display = renderer.read_presented_color();
            export_fog_comparison("fog-disabled.ppm", disabled_fog_display);
            // Fog must measurably affect the background at the selected calibration.
            // A low artistic light multiplier can darken it rather than brighten it.
            // Use clear background rays with substantial measured fog so opaque
            // surface lighting cannot satisfy this contrast check by itself.
            std::size_t visible_haze_pixels = 0;
            for (std::size_t pixel = 0; pixel < startup_transmittance.size(); ++pixel)
                if (initial_camera_depth[pixel] == 1.0f && startup_transmittance[pixel] < 0.8 &&
                    std::abs(int(initial_encoded_display[pixel * 4]) -
                        int(disabled_fog_display[pixel * 4])) >= 1)
                    ++visible_haze_pixels;
            if (visible_haze_pixels < 100)
                throw std::runtime_error("Default fog has no measurable effect on the background.");
            std::cout << "Default haze contrast: " << visible_haze_pixels << " background pixels changed by at least1 display code.\n";
            renderer.render({});
            renderer.render(fog_toggle);
            optics = {};
            optics.reset_fog_optics = true;
            renderer.render(optics);
            optics = {};
            optics.fog_extinction_up = true;
            optics.delta_seconds = 1.0f; // Default0.08 ->0.16: T becomes T squared.
            renderer.render(optics);
            const auto doubled_extinction = renderer.read_presented_color();
            for (std::size_t pixel = 0; pixel < startup_transmittance.size(); ++pixel)
            {
                const long expected = std::lround(startup_transmittance[pixel] *
                    startup_transmittance[pixel] * 255.0);
                for (std::size_t channel = 0; channel < 3; ++channel)
                    if (std::abs(long(doubled_extinction[pixel * 4 + channel]) - expected) > 1)
                        throw std::runtime_error("Doubling extinction did not square transmission.");
            }
            optics = {};
            optics.reset_fog_optics = true;
            renderer.render(optics);
            if (renderer.read_presented_color() != outside ||
                renderer.read_scene_color() != initial_color ||
                renderer.read_camera_depth() != initial_camera_depth ||
                renderer.read_density_volume() != density_values)
                throw std::runtime_error("Fog optics reset failed or controls modified source data.");
            // Compare fog output against independent CPU transmission and the
            // current pre-fog HDR target: light controls also change surface lighting.
            // Enter and leave with I enabled, preserving the rest of this fixture.
            if (!defaults.directional_light_angles)
                throw std::runtime_error("Phase fixture requires authored light angles.");
            const double radians_per_degree = std::acos(-1.0) / 180.0;
            const double light_yaw = (*defaults.directional_light_angles)[0] * radians_per_degree;
            const double light_elevation = (*defaults.directional_light_angles)[1] * radians_per_degree;
            std::array<double, 3> phase_light_direction{
                std::cos(light_elevation) * std::sin(light_yaw), std::sin(light_elevation),
                std::cos(light_elevation) * std::cos(light_yaw)};
            const auto check_scattering = [&](const std::vector<double>& transmission,
                                              double intensity, double albedo, double g = 0.0,
                                              double fog_light_multiplier = vr::default_fog_light_multiplier)
            {
                const auto source = renderer.read_scene_color();
                scattering_weights = shadow_weights(25.0, 0.0).scattering;
                auto composed = compose_reference(source, transmission, intensity, albedo, fog_light_multiplier);
                if (g != 0.0)
                {
                    const auto isotropic_source = fog_source_reference(intensity, albedo, fog_light_multiplier);
                    const double half_height = std::tan(25.0 * radians_per_degree);
                    const double half_width = half_height * width / height;
                    for (std::size_t y = 0; y < height; ++y)
                    for (std::size_t x = 0; x < width; ++x)
                    {
                        const double ray_x = -(2.0 * (x + 0.5) / width - 1.0) * half_width;
                        const double ray_y = (1.0 - 2.0 * (y + 0.5) / height) * half_height;
                        const double ray_length = std::sqrt(ray_x * ray_x + ray_y * ray_y + 1.0);
                        // Independently use toward-source dot camera-to-sample;
                        // both sign inversions in actual travel directions cancel.
                        const double cosine = std::clamp((phase_light_direction[0] * ray_x +
                            phase_light_direction[1] * ray_y - phase_light_direction[2]) / ray_length,
                            -1.0, 1.0);
                        const double angular_ratio = (1.0 - g * g) *
                            std::pow(1.0 + g * g - 2.0 * g * cosine, -1.5);
                        const auto pixel = y * width + x;
                        for (std::size_t channel = 0; channel < 3; ++channel)
                            composed[pixel * 4 + channel] = static_cast<float>(
                                source[pixel * 4 + channel] * transmission[pixel] +
                                isotropic_source[channel] * angular_ratio *
                                    (transmission[pixel] == 1.0 ? 0.0 : scattering_weights[pixel]));
                    }
                }
                renderer.render({});
                renderer.render(fog_toggle);
                const auto output = renderer.read_presented_color();
                if (intensity == 1.0 && albedo == 0.0 && g == 0.0)
                    export_fog_comparison("fog-extinction-only.ppm", output);
                for (std::size_t channel = 0; channel < output.size(); ++channel)
                {
                    const float linear = composed[channel];
                    const float expected = channel % 4 == 3 ? linear
                        : encode_srgb(linear / (1.0f + linear));
                    if (std::abs(int(output[channel]) - unorm_byte(expected)) > 1)
                        throw std::runtime_error("Directional fog scattering mismatch: intensity=" +
                            std::to_string(intensity) + " albedo=" + std::to_string(albedo) +
                            " g=" + std::to_string(g) +
                            " channel=" + std::to_string(channel));
                }
                if (renderer.read_scene_color() != source ||
                    renderer.read_camera_depth() != initial_camera_depth)
                    throw std::runtime_error("Scattering output changed source HDR/depth targets.");
                renderer.render({});
                renderer.render(fog_toggle);
            };
            for (double albedo : {0.0, 0.45, 1.0})
            {
                renderer.render(optics); // Reset to extinction0.08/albedo0.9.
                vr::InputState scattering;
                scattering.fog_scattering_down = albedo < 0.9;
                scattering.fog_scattering_up = albedo > 0.9;
                scattering.delta_seconds = albedo == 0.45 ? 0.9f : 2.0f;
                renderer.render(scattering);
                if (renderer.read_presented_color() != outside || renderer.read_scene_color() != initial_color)
                    throw std::runtime_error("Albedo changed transmission or pre-fog surface lighting.");
                check_scattering(startup_transmittance, 1.0, albedo);
            }
            renderer.render(optics);
            for (double multiplier : {0.0, 6.0, 48.0})
            {
                renderer.render(optics);
                vr::InputState fog_light;
                fog_light.fog_light_down = multiplier < vr::default_fog_light_multiplier;
                fog_light.fog_light_up = multiplier > vr::default_fog_light_multiplier;
                fog_light.delta_seconds = multiplier == 6.0
                    ? std::abs(float(multiplier) - vr::default_fog_light_multiplier) / 12.0f : 10.0f;
                renderer.render(fog_light);
                if (renderer.read_presented_color() != outside || renderer.read_scene_color() != initial_color)
                    throw std::runtime_error("Fog light multiplier changed transmission or surface lighting.");
                check_scattering(startup_transmittance, 1.0, 0.9, 0.0, multiplier);
            }
            renderer.render(optics);
            for (double intensity : {0.0, 4.0})
            {
                vr::InputState light;
                light.light_dimmer = intensity == 0.0;
                light.light_brighter = intensity == 4.0;
                light.delta_seconds = 10.0f;
                renderer.render(light);
                if (renderer.read_presented_color() != outside)
                    throw std::runtime_error("Directional intensity changed fog transmission.");
                check_scattering(startup_transmittance, intensity, 0.9);
            }
            vr::InputState reset_scattering;
            reset_scattering.reset_light = reset_scattering.reset_fog_optics = true;
            renderer.render(reset_scattering);
            vr::InputState transparent;
            transparent.fog_extinction_down = true;
            transparent.delta_seconds = 10.0f;
            renderer.render(transparent);
            check_scattering(std::vector<double>(startup_transmittance.size(), 1.0), 1.0, 0.9);
            renderer.render(reset_scattering);
            if (renderer.read_presented_color() != outside ||
                renderer.read_scene_color() != initial_color ||
                renderer.read_density_volume() != density_values)
                throw std::runtime_error("Scattering checks did not restore source data and default transmission.");
            // Nonzero g must affect only angular scattering. Exercise the full
            // authored XYZ light direction, then opposing axial directions so
            // both forward and backward peaks enter the camera's field of view.
            vr::InputState phase;
            phase.fog_phase_up = true;
            phase.delta_seconds = 1.0f; // g0 ->0.5.
            renderer.render(phase);
            if (renderer.read_presented_color() != outside || renderer.read_scene_color() != initial_color)
                throw std::runtime_error("Phase changed transmission or pre-fog surface lighting.");
            check_scattering(startup_transmittance, 1.0, 0.9, 0.5);
            renderer.render(reset_scattering);
            // Rotate the authored toward-light direction to world +Z.
            vr::InputState align_light;
            align_light.light_left = (*defaults.directional_light_angles)[0] > 0.0f;
            align_light.light_right = (*defaults.directional_light_angles)[0] < 0.0f;
            align_light.delta_seconds = std::abs((*defaults.directional_light_angles)[0]) / 60.0f;
            renderer.render(align_light);
            align_light = {};
            align_light.light_down = (*defaults.directional_light_angles)[1] > 0.0f;
            align_light.light_up = (*defaults.directional_light_angles)[1] < 0.0f;
            align_light.delta_seconds = std::abs((*defaults.directional_light_angles)[1]) / 60.0f;
            renderer.render(align_light);
            for (double toward_light_z : {1.0, -1.0})
            {
                phase_light_direction = {0.0, 0.0, toward_light_z};
                const auto surface_before_phase = renderer.read_scene_color();
                for (double g : {0.5, -0.5, 0.8, -0.8})
                {
                    renderer.render(optics); // F5: preserve the rotated light, reset g.
                    phase = {};
                    phase.fog_phase_up = g > 0.0;
                    phase.fog_phase_down = g < 0.0;
                    phase.delta_seconds = std::abs(g) == 0.8 ? 10.0f : 1.0f;
                    renderer.render(phase); // Oversized steps also test both control clamps.
                    if (renderer.read_presented_color() != outside ||
                        renderer.read_scene_color() != surface_before_phase)
                        throw std::runtime_error("Phase controls changed transmission or scene lighting.");
                    check_scattering(startup_transmittance, 1.0, 0.9, g);
                }
                // Reset must override simultaneously held adjustments.
                phase.reset_fog_optics = true;
                renderer.render(phase);
                check_scattering(startup_transmittance, 1.0, 0.9);
                // At nonzero g, a disabled light still supplies no fog light.
                phase = {};
                phase.fog_phase_up = phase.light_dimmer = true;
                phase.delta_seconds = 1.0f;
                renderer.render(phase);
                check_scattering(startup_transmittance, 0.0, 0.9, 0.5);
                phase = {};
                phase.light_brighter = true;
                phase.delta_seconds = 1.0f;
                renderer.render(phase);
                renderer.render(optics);
                if (toward_light_z == 1.0)
                {
                    vr::InputState reverse_light;
                    reverse_light.light_right = true;
                    reverse_light.delta_seconds = 3.0f; // 180 degrees: +Z ->-Z.
                    renderer.render(reverse_light);
                }
            }
            renderer.render(reset_scattering);
            if (renderer.read_presented_color() != outside ||
                renderer.read_scene_color() != initial_color ||
                renderer.read_density_volume() != density_values)
                throw std::runtime_error("Phase checks failed to restore defaults or changed source data.");
            // Same two seconds split across frames: holding M must keep playing.
            vr::InputState animate;
            animate.fog_animation_key = true;
            animate.delta_seconds = 1.0f;
            renderer.render(animate);
            renderer.render(animate);
            const auto after_two_seconds = renderer.read_presented_color();
            if (after_two_seconds == outside)
                throw std::runtime_error("Fog animation did not move the sampled density field.");
            check_fog_image(after_two_seconds, 25.0, 0.1);
            // The reference renders release M; press again to pause, preserving phase.
            animate.delta_seconds = 3.0f;
            renderer.render(animate);
            vr::InputState elapsed;
            elapsed.delta_seconds = 3.0f;
            renderer.render(elapsed);
            if (renderer.read_presented_color() != after_two_seconds)
                throw std::runtime_error("Pausing fog reset or advanced its displacement.");
            animate.delta_seconds = 0.0f;
            renderer.render(animate); // Resume without a jump.
            if (renderer.read_presented_color() != after_two_seconds)
                throw std::runtime_error("Resuming fog changed phase at zero elapsed time.");
            elapsed.delta_seconds = 18.0f;
            renderer.render(elapsed); // 20 running seconds in total: one full tile.
            const auto after_full_cycle = renderer.read_presented_color();
            // A float-derived rate can leave a tiny phase remainder after a cycle.
            // Permit one display-code rounding step, as in the fog image reference.
            int cycle_max_difference = 0;
            for (std::size_t channel = 0; channel < outside.size(); ++channel)
                cycle_max_difference = std::max(cycle_max_difference,
                    std::abs(int(after_full_cycle[channel]) - int(outside[channel])));
            if (cycle_max_difference > 1)
                throw std::runtime_error("A complete fog animation cycle did not restore the initial field; max byte difference=" +
                    std::to_string(cycle_max_difference));
            std::cout << "Fog full-cycle max display-byte difference: " << cycle_max_difference << '\n';
            vr::InputState raw_slice;
            raw_slice.density_slice_key = true;
            raw_slice.delta_seconds = 1.0f;
            renderer.render(raw_slice);
            if (renderer.read_presented_color() != initial_slice_display ||
                renderer.read_density_volume() != density_values)
                throw std::runtime_error("Animation changed the raw density slice or stored voxels.");
            renderer.render({});
            raw_slice.delta_seconds = 0.0f;
            renderer.render(raw_slice); // Restore I.
            vr::InputState reset_animation;
            reset_animation.reset_fog_animation = true;
            renderer.render(reset_animation);
            elapsed.delta_seconds = 2.0f;
            renderer.render(elapsed);
            if (renderer.read_presented_color() != outside)
                throw std::runtime_error("Fog reset failed to restore phase zero and pause.");
            animate.delta_seconds = 2.0f;
            renderer.render(animate);
            if (renderer.read_presented_color() != after_two_seconds)
                throw std::runtime_error("Fog displacement depends on frame count instead of elapsed time.");
            renderer.render(reset_animation);
            vr::InputState back_up;
            back_up.camera_scroll_steps = -40; // Far enough back to see around the box.
            renderer.render(back_up);
            const auto distant = renderer.read_presented_color();
            check_fog_image(distant, 85.0);
            bool has_miss = false;
            for (std::size_t pixel = 0; pixel < distant.size(); pixel += 4)
                has_miss |= distant[pixel + 2] == 255;
            if (!has_miss)
                throw std::runtime_error("Distant fog box has no white misses around its silhouette.");
            vr::InputState reset;
            reset.reset_camera = true;
            renderer.render(reset);
            vr::InputState travel;
            travel.camera_scroll_steps = 20; // 30 units forward: z25 -> z-5, inside.
            renderer.render(travel);
            const auto inside = renderer.read_presented_color();
            check_fog_image(inside, -5.0);
            travel.camera_scroll_steps = 10;
            renderer.render(travel); // z-20, approaching the exit.
            const auto near_exit = renderer.read_presented_color();
            check_fog_image(near_exit, -20.0);
            renderer.render(travel); // z-35, entire box behind forward rays.
            const auto past_box = renderer.read_presented_color();
            check_fog_image(past_box, -35.0);
            for (std::size_t pixel = 0; pixel < past_box.size(); pixel += 4)
                if (past_box[pixel] != 255 || past_box[pixel + 1] != 255 || past_box[pixel + 2] != 255)
                    throw std::runtime_error("Fog box behind the camera still produces an interval.");
            renderer.render(reset);
            if (renderer.read_presented_color() != outside)
                throw std::runtime_error("Camera reset did not restore fog intervals.");
            renderer.render(fog_toggle);
            if (renderer.read_presented_color() != initial_encoded_display)
                throw std::runtime_error("Disabling I did not restore scene output.");
            std::cout << "Fog depth pixels: clear=" << clear_hits << " hidden=" << hidden_hits
                << " shortened=" << shortened_hits << " beyond=" << beyond_hits << "\n";
            // This scene encloses its visible geometry in the fog box, so before-entry
            // and beyond-exit opaque samples are not required from these camera poses.
            if (clear_hits == 0 || shortened_hits == 0)
                throw std::runtime_error("Fog depth fixture needs both clear and shortened intervals.");
            if (maximum_mean_density - minimum_mean_density < 0.05)
                throw std::runtime_error("Fog integration fixture needs differing mean densities along rays.");
            scattering_weights = startup_scattering_weights;
            std::cout << "Ray mean density range: " << minimum_mean_density << ".."
                << maximum_mean_density << "\n";
        }
        // Ray preview must encode directions, independently of position and surfaces.
        vr::InputState ray_toggle;
        ray_toggle.ray_preview_key = true;
        renderer.render(ray_toggle);
        const auto initial_rays = renderer.read_presented_color();
        if (initial_rays == initial_encoded_display || initial_rays.empty())
            throw std::runtime_error("Ray preview did not replace scene output.");
        bool varying_rays = false;
        for (std::size_t i = 0; i < initial_rays.size(); i += 4)
        {
            float length_squared = 0.0f;
            for (std::size_t channel = 0; channel < 3; ++channel)
            {
                const float component = initial_rays[i + channel] / 255.0f * 2.0f - 1.0f;
                length_squared += component * component;
                varying_rays |= initial_rays[i + channel] != initial_rays[channel];
            }
            // Allow for quantization through the 8-bit diagnostic output.
            if (std::abs(length_squared - 1.0f) > 0.015f || initial_rays[i + 3] != 255)
                throw std::runtime_error("Ray preview does not encode unit directions.");
        }
        if (!varying_rays || renderer.read_camera_depth() != initial_camera_depth ||
            renderer.read_scene_color() != initial_color)
            throw std::runtime_error("Ray preview is uniform or changed source geometry/lighting.");
        renderer.render(ray_toggle);
        if (renderer.read_presented_color() != initial_rays)
            throw std::runtime_error("Held U toggled ray preview repeatedly.");
        vr::InputState ray_motion;
        ray_motion.right = true;
        ray_motion.delta_seconds = 0.1f;
        renderer.render(ray_motion);
        if (renderer.read_presented_color() != initial_rays ||
            renderer.read_camera_depth() == initial_camera_depth)
            throw std::runtime_error("Camera translation failed or changed ray directions.");
        ray_motion = {};
        ray_motion.mouse_down = ray_motion.cursor_valid = true;
        renderer.render(ray_motion); // Establish drag origin.
        ray_motion.mouse_x = 100;
        ray_motion.mouse_y = -40;
        renderer.render(ray_motion);
        if (renderer.read_presented_color() == initial_rays)
            throw std::runtime_error("Camera rotation did not change ray directions.");
        ray_motion = {};
        ray_motion.reset_camera = true;
        renderer.render(ray_motion);
        if (renderer.read_presented_color() != initial_rays)
            throw std::runtime_error("Camera reset did not restore ray directions.");
        renderer.render(ray_toggle);
        if (renderer.read_presented_color() != initial_encoded_display)
            throw std::runtime_error("Disabling ray preview did not restore scene output.");
        vr::InputState ambient;
        ambient.ambient_dimmer = true;
        ambient.delta_seconds = 1.0f;
        renderer.render(ambient); // Default multiplier1 -> ambient off.
        const auto no_ambient = renderer.read_scene_color();
        bool ambient_changed_pixels = false;
        for (std::size_t i = 0; i < initial_color.size(); ++i)
        {
            if (i % 4 == 3) continue;
            if (no_ambient[i] > initial_color[i] + 0.001f)
                throw std::runtime_error("Reducing ambient unexpectedly brightened the scene.");
            ambient_changed_pixels |= no_ambient[i] < initial_color[i] - 0.001f;
        }
        if (!ambient_changed_pixels || renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Ambient control did not change lighting independently of geometry.");
        ambient = {};
        ambient.ambient_brighter = true;
        ambient.delta_seconds = 0.5f;
        renderer.render(ambient);
        if (renderer.read_scene_color() == no_ambient)
            throw std::runtime_error("Increasing ambient did not restore fill lighting.");
        ambient.reset_ambient = true; // Reset must override held adjustment.
        renderer.render(ambient);
        if (renderer.read_scene_color() != initial_color ||
            renderer.read_presented_color() != initial_encoded_display)
            throw std::runtime_error("Ambient reset did not reproduce default scene/display pixels.");
        const auto initial_composed = compose_reference(initial_color, startup_transmittance);
        if (initial_encoded_display.size() != initial_color.size())
            throw std::runtime_error("Encoded output dimensions disagree.");
        for (std::size_t channel = 0; channel < initial_color.size(); ++channel)
        {
            const float source = initial_composed[channel];
            const float expected = channel % 4 == 3 ? source : encode_srgb(source / (1.0f + source));
            if (std::abs(int(initial_encoded_display[channel]) - unorm_byte(expected)) > 1)
                throw std::runtime_error("Default display encoding differs from linear HDR processing then sRGB.");
        }
        vr::InputState encoding_toggle;
        encoding_toggle.display_encoding_key = true;
        renderer.render(encoding_toggle);
        const auto initial_mapped_display = renderer.read_presented_color();
        if (initial_mapped_display == initial_encoded_display)
            throw std::runtime_error("V did not change the output.");
        renderer.render(encoding_toggle);
        if (renderer.read_presented_color() != initial_mapped_display)
            throw std::runtime_error("Held V toggled display encoding repeatedly.");
        renderer.render({});
        if (renderer.read_scene_color() != initial_color || renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Display encoding changed source scene color/depth.");
        if (initial_mapped_display.size() != initial_color.size())
            throw std::runtime_error("Tone-mapped output dimensions disagree.");
        for (std::size_t channel = 0; channel < initial_color.size(); ++channel)
        {
            const float source = initial_composed[channel];
            const float expected = channel % 4 == 3 ? source : source / (1.0f + source);
            if (std::abs(int(initial_mapped_display[channel]) - unorm_byte(expected)) > 1)
                throw std::runtime_error("Default tone mapping does not match HDR scene color.");
        }
        // Keep the earlier exposure-only regressions, with tone mapping disabled.
        vr::InputState tone_toggle;
        tone_toggle.tone_mapping_key = true;
        renderer.render(tone_toggle);
        const auto initial_display = renderer.read_presented_color();
        if (initial_display == initial_mapped_display)
            throw std::runtime_error("T did not change the rendered output.");
        renderer.render(tone_toggle);
        if (renderer.read_presented_color() != initial_display)
            throw std::runtime_error("Held T toggled tone mapping repeatedly.");
        renderer.render({});
        const auto verify_copy = [&](const std::vector<float>& source,
                                     const std::vector<std::uint8_t>& output)
        {
            if (source.size() != output.size())
                throw std::runtime_error("Scene and output dimensions disagree.");
            for (std::size_t channel = 0; channel < source.size(); ++channel)
                if (!std::isfinite(source[channel]) ||
                    std::abs(int(output[channel]) - unorm_byte(source[channel])) > 1)
                    throw std::runtime_error("Fullscreen output differs from clamped HDR scene color.");
        };
        verify_copy(initial_composed, initial_display);
        std::size_t camera_covered = 0;
        for (float depth : initial_camera_depth)
        {
            if (!std::isfinite(depth) || depth < 0 || depth > 1)
                throw std::runtime_error("Invalid camera depth readback.");
            if (depth < 1) ++camera_covered;
        }
        if (camera_covered < 1000)
            throw std::runtime_error("Camera depth contains no substantial scene geometry.");
        RECT client{};
        GetClientRect(window, &client);
        const auto export_color = [&](const char* path, const std::vector<std::uint8_t>& pixels)
        {
            std::ofstream file(path, std::ios::binary);
            file << "P6\n" << client.right << ' ' << client.bottom << "\n255\n";
            for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4)
                file.write(reinterpret_cast<const char*>(pixels.data() + pixel), 3);
        };
        export_color("scene-color.ppm", initial_display);
        export_color("density-slice16.ppm", initial_slice_display);
        export_color("density-frequency8.ppm", frequency_slices[0]);
        export_color("density-frequency2.ppm", frequency_slices[1]);
        export_color("density-two-octaves.ppm", two_octave_slice);
        export_color("fog-two-octaves.ppm", two_octave_fog);
        export_color("density-slice17.ppm", next_slice_display);
        vr::InputState desaturate;
        desaturate.desaturation_key = true;
        renderer.render(desaturate);
        const auto grayscale = renderer.read_presented_color();
        if (renderer.read_scene_color() != initial_color || renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Desaturation modified the source scene color/depth.");
        for (std::size_t pixel = 0; pixel < grayscale.size(); pixel += 4)
        {
            const auto expected = unorm_byte(initial_composed[pixel] * 0.2126f +
                initial_composed[pixel + 1] * 0.7152f + initial_composed[pixel + 2] * 0.0722f);
            if (grayscale[pixel] != grayscale[pixel + 1] || grayscale[pixel] != grayscale[pixel + 2] ||
                std::abs(int(grayscale[pixel]) - expected) > 1)
                throw std::runtime_error("Desaturation output does not match scene color.");
        }
        export_color("scene-grayscale.ppm", grayscale);
        renderer.render(desaturate); // Holding G does not toggle again.
        if (renderer.read_presented_color() != grayscale)
            throw std::runtime_error("Held G changed the output mode.");
        renderer.render({});
        renderer.render(desaturate); // Restore unchanged-color output.
        vr::InputState camera_preview;
        camera_preview.camera_depth_preview_key = true;
        renderer.render(camera_preview);
        const auto depth_preview = renderer.read_presented_color();
        for (std::size_t pixel = 0; pixel < initial_camera_depth.size(); ++pixel)
        {
            const auto expected = std::lround(initial_camera_depth[pixel] * 255);
            for (unsigned channel = 0; channel < 3; ++channel)
                if (std::abs(int(depth_preview[pixel * 4 + channel]) - expected) > 1)
                    throw std::runtime_error("Camera depth SRV does not match the rasterized depth.");
        }
        export_color("camera-depth.ppm", depth_preview);
        renderer.render(camera_preview);
        if (renderer.read_presented_color() != depth_preview)
            throw std::runtime_error("Held J changed the output mode.");
        renderer.render({});
        renderer.render(camera_preview);
        if (renderer.read_presented_color() != initial_display)
            throw std::runtime_error("Leaving camera depth preview did not restore scene color.");
        renderer.render({});
        // Preserve real over-range lighting in the scene target until final display output.
        vr::InputState brighter;
        brighter.delta_seconds = 0.1f;
        brighter.light_brighter = true;
        for (int frame = 0; frame < 31; ++frame) renderer.render(brighter);
        const auto bright_color = renderer.read_scene_color();
        const auto bright_composed = compose_reference(bright_color, startup_transmittance, 4.0);
        const auto bright_display = renderer.read_presented_color();
        const auto bright_settings = renderer.panel_values();
        verify_copy(bright_composed, bright_display);
        std::size_t over_range = 0, brightest_channel = 0;
        float brightest = 0;
        for (std::size_t channel = 0; channel < bright_color.size(); ++channel)
        {
            if (channel % 4 == 3) continue;
            if (bright_color[channel] > 1.0f) ++over_range;
            if (bright_color[channel] > brightest)
            {
                brightest = bright_color[channel];
                brightest_channel = channel;
            }
        }
        if (over_range == 0)
            throw std::runtime_error("Bright scene must retain RGB values above one in the HDR target.");
        const auto bright_pixel = brightest_channel - brightest_channel % 4;
        std::cout << "HDR scene: " << over_range << " RGB channels above 1; brightest pixel RGB=("
            << bright_color[bright_pixel] << ',' << bright_color[bright_pixel + 1] << ','
            << bright_color[bright_pixel + 2] << "), display RGB=("
            << int(bright_display[bright_pixel]) << ',' << int(bright_display[bright_pixel + 1]) << ','
            << int(bright_display[bright_pixel + 2]) << ").\n";
        export_color("hdr-bright-output.ppm", bright_display);
        // Exercise the learner's exposure path with actual HDR source values.
        const auto exposure_shadow_depth = renderer.read_shadow_depth();
        const auto expects_hdr_marker = [](const std::vector<float>& source,
                                            const std::vector<std::uint8_t>& output, std::size_t pixel)
        {
            const float maximum = std::max({source[pixel], source[pixel + 1], source[pixel + 2]});
            // CPU/GPU filtering/integration is not bit-exact at the strict >1 cutoff.
            // Allow half one 8-bit linear code around it; within that band accept
            // either complete valid branch, still checking every output channel.
            // Else require the reference branch. Stronger fog lighting amplifies
            // small transmission differences (observed CPU0.999886, GPU marked).
            if (std::abs(maximum - 1.0f) <= 0.5f / 255.0f)
                return output[pixel] == 255 && output[pixel + 1] == 0 && output[pixel + 2] == 255;
            return maximum > 1.0f;
        };
        const auto verify_exposure = [&](float scale, bool gray, bool overlay,
                                         bool tone_mapped = false, bool encoded = false)
        {
            const auto output = renderer.read_presented_color();
            if (output.size() != bright_color.size())
                throw std::runtime_error("Exposure output dimensions disagree.");
            for (std::size_t pixel = 0; pixel < output.size(); pixel += 4)
            {
                const bool marked = overlay && expects_hdr_marker(bright_composed, output, pixel);
                const float luminance = bright_composed[pixel] * 0.2126f +
                    bright_composed[pixel + 1] * 0.7152f + bright_composed[pixel + 2] * 0.0722f;
                for (unsigned channel = 0; channel < 4; ++channel)
                {
                    float expected = bright_composed[pixel + channel];
                    if (channel < 3)
                    {
                        expected = marked ? (channel == 1 ? 0.0f : 1.0f)
                            : scale * (gray ? luminance : expected);
                        if (tone_mapped && !marked) expected /= 1.0f + expected;
                        if (encoded && !marked) expected = encode_srgb(expected);
                    }
                    if (std::abs(int(output[pixel + channel]) - unorm_byte(expected)) > 1)
                        throw std::runtime_error("Output mismatch: pixel=" + std::to_string(pixel / 4) +
                            " channel=" + std::to_string(channel) + " scale=" + std::to_string(scale) +
                            " gray=" + std::to_string(gray) + " overlay=" + std::to_string(overlay) +
                            " tone_mapped=" + std::to_string(tone_mapped) +
                            " encoded=" + std::to_string(encoded) +
                            " composed_max=" + std::to_string(std::max({bright_composed[pixel],
                                bright_composed[pixel + 1], bright_composed[pixel + 2]})) +
                            " expected=" + std::to_string(unorm_byte(expected)) +
                            " actual=" + std::to_string(output[pixel + channel]));
                }
            }
            if (renderer.read_scene_color() != bright_color ||
                renderer.read_camera_depth() != initial_camera_depth ||
                renderer.read_shadow_depth() != exposure_shadow_depth)
                throw std::runtime_error("Exposure changed scene color or geometric depth.");
        };
        vr::InputState exposure;
        exposure.exposure_down = true;
        exposure.delta_seconds = 1.0f;
        renderer.render(exposure); // -1 stop
        verify_exposure(0.5f, false, false);
        renderer.render(exposure); // -2 stops, different frame slot
        verify_exposure(0.25f, false, false);
        renderer.render(encoding_toggle);
        verify_exposure(0.25f, false, false, false, true);
        // At -8 stops the scene exercises the near-black segment of sRGB too.
        for (int step = 0; step < 6; ++step) renderer.render(exposure);
        verify_exposure(1.0f / 256.0f, false, false, false, true);
        vr::InputState restore_exposure;
        restore_exposure.exposure_up = true;
        restore_exposure.delta_seconds = 1.0f;
        for (int step = 0; step < 6; ++step) renderer.render(restore_exposure);
        renderer.render(encoding_toggle);
        verify_exposure(0.25f, false, false);
        renderer.render(desaturate);
        verify_exposure(0.25f, true, false);
        renderer.render({});
        renderer.render(desaturate);
        vr::InputState exposure_overlay;
        exposure_overlay.hdr_debug_key = true;
        renderer.render(exposure_overlay);
        verify_exposure(0.25f, false, true);
        renderer.render({});
        renderer.render(exposure_overlay);
        renderer.render(camera_preview);
        if (renderer.read_presented_color() != depth_preview)
            throw std::runtime_error("Exposure changed the camera-depth preview.");
        renderer.render({});
        renderer.render(camera_preview);
        vr::InputState exposure_shadow;
        exposure_shadow.shadow_preview_key = true;
        renderer.render(exposure_shadow);
        const auto shadow_at_low_exposure = renderer.read_presented_color();
        exposure = {};
        exposure.reset_exposure = true;
        renderer.render(exposure);
        if (renderer.read_presented_color() != shadow_at_low_exposure)
            throw std::runtime_error("Exposure changed the shadow-depth preview.");
        renderer.render(exposure_shadow);
        verify_exposure(1.0f, false, false);
        exposure = {};
        exposure.exposure_up = true;
        exposure.delta_seconds = 1.0f;
        renderer.render(exposure);
        verify_exposure(2.0f, false, false);
        renderer.render(tone_toggle);
        verify_exposure(2.0f, false, false, true);
        renderer.render(encoding_toggle);
        verify_exposure(2.0f, false, false, true, true);
        renderer.render(desaturate);
        verify_exposure(2.0f, true, false, true, true);
        renderer.render({});
        renderer.render(desaturate);
        renderer.render(exposure_overlay);
        verify_exposure(2.0f, false, true, true, true);
        renderer.render({});
        renderer.render(exposure_overlay);
        renderer.render(camera_preview);
        if (renderer.read_presented_color() != depth_preview)
            throw std::runtime_error("Tone mapping changed the camera-depth preview.");
        renderer.render({});
        renderer.render(camera_preview);
        renderer.render(exposure_shadow);
        if (renderer.read_presented_color() != shadow_at_low_exposure)
            throw std::runtime_error("Tone mapping changed the shadow-depth preview.");
        renderer.render({});
        renderer.render(exposure_shadow);
        renderer.render(tone_toggle); // Restore exposure-only output for earlier checks.
        verify_exposure(2.0f, false, false, false, true);
        renderer.render(encoding_toggle); // Retain earlier V-off regression expectations.
        verify_exposure(2.0f, false, false);
        exposure = {};
        exposure.reset_exposure = true;
        renderer.render(exposure);
        if (renderer.read_presented_color() != bright_display)
            throw std::runtime_error("Exposure reset did not restore the original output.");
        const auto verify_hdr_overlay = [&](const std::vector<float>& source,
                                             const std::vector<std::uint8_t>& output)
        {
            if (source.size() != output.size())
                throw std::runtime_error("HDR diagnostic dimensions disagree.");
            std::size_t marked = 0;
            for (std::size_t pixel = 0; pixel < source.size(); pixel += 4)
            {
                const bool above_range = expects_hdr_marker(source, output, pixel);
                if (above_range) ++marked;
                for (unsigned channel = 0; channel < 4; ++channel)
                {
                    const auto expected = above_range && channel < 3
                        ? (channel == 1 ? 0L : 255L) : unorm_byte(source[pixel + channel]);
                    if (std::abs(int(output[pixel + channel]) - expected) > 1)
                        throw std::runtime_error("HDR diagnostic output disagrees with the source RGB range.");
                }
            }
            return marked;
        };
        vr::InputState hdr_toggle;
        hdr_toggle.hdr_debug_key = true;
        renderer.render(hdr_toggle);
        const auto bright_overlay = renderer.read_presented_color();
        const auto bright_marked = verify_hdr_overlay(bright_composed, bright_overlay);
        if (renderer.read_scene_color() != bright_color || renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("HDR diagnostic altered scene color/depth.");
        export_color("hdr-highlight.ppm", bright_overlay);
        renderer.render(hdr_toggle); // Held K must not toggle repeatedly.
        if (renderer.read_presented_color() != bright_overlay)
            throw std::runtime_error("Held K changed the diagnostic mode.");
        // Isolate K restoration from the subsequent 82 frames of light changes.
        renderer.render({});
        renderer.render(hdr_toggle);
        if (renderer.read_presented_color() != bright_display)
            throw std::runtime_error("Disabling HDR diagnostic did not restore normal output.");
        renderer.render({});
        renderer.render(hdr_toggle);
        vr::InputState dimmer;
        dimmer.delta_seconds = 0.1f;
        dimmer.light_dimmer = true;
        for (int frame = 0; frame < 41; ++frame) renderer.render(dimmer);
        const auto dim_marked = verify_hdr_overlay(
            compose_reference(renderer.read_scene_color(), startup_transmittance, 0.0), renderer.read_presented_color());
        if (dim_marked >= bright_marked)
            throw std::runtime_error("Reducing directional intensity did not reduce HDR highlight coverage.");
        for (int frame = 0; frame < 41; ++frame) renderer.render(brighter);
        renderer.render(hdr_toggle); // Re-press K to restore the normal output.
        const auto restored_display = renderer.read_presented_color();
        if (!(renderer.panel_values() == bright_settings) || renderer.read_scene_color() != bright_color)
            throw std::runtime_error("Light ramp did not restore the original settings and HDR scene.");
        verify_copy(bright_composed, restored_display);
        // Bound the final display difference independently of the CPU reference.
        for (std::size_t i = 0; i < bright_display.size(); ++i)
            if (std::abs(int(restored_display[i]) - int(bright_display[i])) > 1)
                throw std::runtime_error("Restored light changed output by more than one display level.");
        std::cout << "HDR diagnostic: " << bright_marked << " highlighted pixels at intensity4, "
            << dim_marked << " at intensity0; source preservation and K hold/re-press passed.\n";
        renderer.render(desaturate);
        const auto bright_gray = renderer.read_presented_color();
        for (std::size_t pixel = 0; pixel < bright_gray.size(); pixel += 4)
        {
            const auto expected = unorm_byte(bright_composed[pixel] * 0.2126f +
                bright_composed[pixel + 1] * 0.7152f + bright_composed[pixel + 2] * 0.0722f);
            if (std::abs(int(bright_gray[pixel]) - expected) > 1 ||
                bright_gray[pixel] != bright_gray[pixel + 1] || bright_gray[pixel] != bright_gray[pixel + 2])
                throw std::runtime_error("Desaturation clamped HDR inputs before computing grayscale.");
        }
        renderer.render({});
        renderer.render(desaturate);
        vr::InputState reset_light;
        reset_light.reset_light = true;
        renderer.render(reset_light);
        if (renderer.read_scene_color() != initial_color)
            throw std::runtime_error("Light reset did not restore the original HDR scene color.");
        const auto initial_depth = renderer.read_shadow_depth();
        std::size_t covered = 0, clear = 0;
        for (float depth : initial_depth)
        {
            if (!std::isfinite(depth) || depth < 0 || depth > 1)
                throw std::runtime_error("Invalid shadow depth readback.");
            if (depth < 1) ++covered; else ++clear;
        }
        if (covered < 1000 || clear < 1000)
            throw std::runtime_error("Shadow map must contain geometry and untouched clear texels.");
        // Export raw depth as grayscale for inspection, without remapping its range.
        std::ofstream preview("shadow-depth.pgm", std::ios::binary);
        const auto side = static_cast<unsigned>(std::sqrt(initial_depth.size()));
        preview << "P5\n" << side << ' ' << side << "\n255\n";
        for (float depth : initial_depth)
        {
            const auto value = static_cast<unsigned char>(std::lround(depth * 255));
            preview.write(reinterpret_cast<const char*>(&value), 1);
        }
        preview.close();
        vr::InputState camera_move;
        camera_move.delta_seconds = 0.1f;
        camera_move.right = camera_move.forward = true;
        renderer.render(camera_move);
        if (initial_depth != renderer.read_shadow_depth())
            throw std::runtime_error("Camera movement changed the light depth map.");
        if (initial_camera_depth == renderer.read_camera_depth())
            throw std::runtime_error("Camera movement did not change camera depth.");
        const auto moved_camera_depth = renderer.read_camera_depth();
        vr::InputState intensity;
        intensity.delta_seconds = 0.1f;
        intensity.light_dimmer = true;
        renderer.render(intensity);
        if (initial_depth != renderer.read_shadow_depth())
            throw std::runtime_error("Light intensity changed geometric depth.");
        if (moved_camera_depth != renderer.read_camera_depth())
            throw std::runtime_error("Light intensity changed camera depth.");
        vr::InputState rotate;
        rotate.delta_seconds = 0.1f;
        rotate.light_right = true;
        renderer.render(rotate);
        if (initial_depth == renderer.read_shadow_depth())
            throw std::runtime_error("Light rotation did not change its depth map.");
        std::cout << "Shadow depth readback: " << covered << " geometry texels, " << clear
            << " clear texels; camera/intensity invariance and light rotation passed.\n";
        // Exercise both buffered slots, scene PSOs and fullscreen output modes on the imported scene.
        for (int step = 0; step < 32; ++step)
        {
            vr::InputState input;
            input.delta_seconds = 1.0f / 60;
            input.light_right = true;
            input.light_dimmer = step < 16;
            input.light_brighter = step >= 16;
            input.culling_key = step % 4 == 0;
            input.desaturation_key = step % 8 < 2; // Include held-key frames.
            input.point_light_key = step % 8 < 2;
            input.spot_light_key = step % 8 >= 4 && step % 8 < 6;
            input.shadow_preview_key = step % 8 < 2;
            input.camera_depth_preview_key = step % 8 >= 4 && step % 8 < 6;
            input.hdr_debug_key = step % 8 < 2;
            renderer.render(input);
        }
        renderer.resize(0, 0);
        renderer.render({});
        vr::InputState show_depth;
        show_depth.shadow_preview_key = true;
        renderer.render(show_depth); // Minimized input must not alter state.
        renderer.resize(640, 360);
        renderer.render(show_depth); // Enable the square preview during resize checks.
        for (int frame = 0; frame < 4; ++frame) renderer.render({});
        renderer.resize(640, 360);
        renderer.resize(1200, 400);
        for (int frame = 0; frame < 4; ++frame) renderer.render({});
        renderer.resize(400, 900);
        for (int frame = 0; frame < 4; ++frame) renderer.render({});
        renderer.resize(600, 600);
        for (int frame = 0; frame < 4; ++frame) renderer.render({});
        vr::InputState hide_shadow;
        hide_shadow.shadow_preview_key = true;
        renderer.render(hide_shadow); // H was enabled before the resize sequence.
        renderer.render(camera_preview); // J now shows the replacement camera-depth SRV.
        const auto resized_depth = renderer.read_camera_depth();
        const auto resized_preview = renderer.read_presented_color();
        if (resized_depth.size() != 600 * 600 || resized_preview.size() != 600 * 600 * 4)
            throw std::runtime_error("Scene target size did not follow resize.");
        for (std::size_t pixel = 0; pixel < resized_depth.size(); ++pixel)
            if (std::abs(int(resized_preview[pixel * 4]) - std::lround(resized_depth[pixel] * 255)) > 1)
                throw std::runtime_error("Resize left a stale camera-depth SRV.");
        renderer.render({});
        renderer.render(camera_preview); // Restore color output.
        renderer.resize(0, 0);
        renderer.render({});
        renderer.resize(600, 600); // Restore at the same size as before minimizing.
        renderer.render({});
        renderer.resize(960, 540);
        for (int frame = 0; frame < 4; ++frame) renderer.render({});
        vr::InputState toggle;
        toggle.desaturation_key = true;
        renderer.render(toggle); // Enable post-processing before resize.
        renderer.render({});
        renderer.resize(800, 450);
        renderer.render({});
        renderer.render(toggle); // Disable after sampling the replacement scene texture.
        for (int frame = 0; frame < 4; ++frame) renderer.render({});
        vr::InputState resized_light;
        resized_light.reset_light = true; // Known intensity1 after earlier light-control stress.
        renderer.render(resized_light);
        const auto resized_source = renderer.read_scene_color();
        const auto resized_output = renderer.read_presented_color();
        vr::InputState resized_fog_preview;
        resized_fog_preview.fog_interval_preview_key = true;
        renderer.render(resized_fog_preview);
        const auto resized_transmission = renderer.read_presented_color();
        // At this arbitrary moved/rotated pose, geometric visibility is bounded
        // by0..1. Check the full image against extinction-only and unshadowed
        // limits, accounting for I's half-byte quantization. Exact CPU shadow
        // composition is checked above at the controlled camera/light fixtures.
        const auto resized_fog_rgb = fog_source_reference();
        for (std::size_t channel = 0; channel < resized_output.size(); ++channel)
        {
            const auto component = channel % 4;
            float lower = resized_source[channel], upper = lower;
            if (component < 3)
            {
                const float transmission = resized_transmission[channel - component] / 255.0f;
                const float t_low = std::max(0.0f, transmission - 0.5f / 255.0f);
                const float t_high = std::min(1.0f, transmission + 0.5f / 255.0f);
                const float fog_source = static_cast<float>(resized_fog_rgb[component]);
                lower = resized_source[channel] * t_low;
                upper = std::max(resized_source[channel] * t_low + fog_source * (1 - t_low),
                    resized_source[channel] * t_high + fog_source * (1 - t_high));
            }
            if (resized_output[channel] < unorm_byte(lower) - 1 ||
                resized_output[channel] > unorm_byte(upper) + 1)
                throw std::runtime_error("Resized output disagrees with fogged HDR color.");
        }
        renderer.render({});
        renderer.render(resized_fog_preview);
        if (renderer.read_presented_color() != resized_output || renderer.read_scene_color() != resized_source)
            throw std::runtime_error("Resized fog diagnostic failed to preserve/restore scene output.");
        if (renderer.read_density_volume() != vr::generate_density_volume())
            throw std::runtime_error("Resize or rendering changed the static density texture.");
        renderer.render(density_preview);
        check_density_slice(renderer.read_presented_color(), 16, 800, 450);
        renderer.render({});
        renderer.render(density_preview);
        if (renderer.read_presented_color() != resized_output)
            throw std::runtime_error("Resized density preview failed to restore output.");
        std::cout << "Initialization, runtime shaders, draws, minimize/restore and resize passed.\n";
        std::cout << "Debug-layer validation: " << (renderer.validate_debug_layer() ? "passed" : "unavailable") << '\n';
        }
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    DestroyWindow(window);
    UnregisterClassA(window_class.lpszClassName, instance);
    return result;
}
