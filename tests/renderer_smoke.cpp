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
        vr::InputState intensity;
        intensity.delta_seconds = 0.1f;
        intensity.light_dimmer = true;
        renderer.render(intensity);
        if (initial_depth != renderer.read_shadow_depth())
            throw std::runtime_error("Light intensity changed geometric depth.");
        vr::InputState rotate;
        rotate.delta_seconds = 0.1f;
        rotate.light_right = true;
        renderer.render(rotate);
        if (initial_depth == renderer.read_shadow_depth())
            throw std::runtime_error("Light rotation did not change its depth map.");
        std::cout << "Shadow depth readback: " << covered << " geometry texels, " << clear
            << " clear texels; camera/intensity invariance and light rotation passed.\n";
        // Exercise both buffered slots, both scene PSOs and post-process bypass on the imported scene.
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
