#include "renderer/renderer.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <fstream>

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
        renderer.render({});
        const auto initial_color = renderer.read_scene_color();
        const auto initial_camera_depth = renderer.read_camera_depth();
        if (initial_color != renderer.read_presented_color())
            throw std::runtime_error("Normal fullscreen output differs from scene color.");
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
        export_color("scene-color.ppm", initial_color);
        vr::InputState desaturate;
        desaturate.desaturation_key = true;
        renderer.render(desaturate);
        const auto grayscale = renderer.read_presented_color();
        if (renderer.read_scene_color() != initial_color || renderer.read_camera_depth() != initial_camera_depth)
            throw std::runtime_error("Desaturation modified the source scene color/depth.");
        for (std::size_t pixel = 0; pixel < grayscale.size(); pixel += 4)
        {
            const auto expected = std::lround(initial_color[pixel] * 0.2126f +
                initial_color[pixel + 1] * 0.7152f + initial_color[pixel + 2] * 0.0722f);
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
        if (renderer.read_presented_color() != initial_color)
            throw std::runtime_error("Leaving camera depth preview did not restore scene color.");
        renderer.render({});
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
        std::cout << "Initialization, runtime shaders, draws, minimize/restore and resize passed.\n";
        std::cout << "Debug-layer validation: " << (renderer.validate_debug_layer() ? "passed" : "unavailable") << '\n';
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
