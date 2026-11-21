#include "renderer/renderer.h"

#include <iostream>
#include <stdexcept>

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
            renderer.render(input);
        }
        renderer.resize(0, 0);
        renderer.render({});
        renderer.resize(640, 360);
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
