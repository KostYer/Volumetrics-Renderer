#include "renderer/renderer.h"
#include "platform/window_aspect.h"

#include <exception>
#include <stdexcept>
#include <algorithm>
#include <chrono>

using namespace vr;

namespace
{
bool is_key_down(int virtual_key)
{
    return (GetAsyncKeyState(virtual_key) & 0x8000) != 0;
}

struct WindowState
{
    Renderer* renderer = nullptr;
};

struct WindowOwner
{
    WindowOwner() = default;
    WindowOwner(const WindowOwner&) = delete;
    WindowOwner& operator=(const WindowOwner&) = delete;
    HWND handle = nullptr;
    ~WindowOwner()
    {
        if (handle != nullptr && IsWindow(handle))
        {
            DestroyWindow(handle);
        }
    }
};

InputState poll_input()
{
    InputState input{};
    input.forward = is_key_down('W');
    input.backward = is_key_down('S');
    input.right = is_key_down('D');
    input.left = is_key_down('A');
    input.up = is_key_down('E');
    input.down = is_key_down('Q');
    input.reset_camera = is_key_down('R');
    input.culling_key = is_key_down('C');
    input.desaturation_key = is_key_down('G');
    input.light_left = is_key_down(VK_LEFT);
    input.light_right = is_key_down(VK_RIGHT);
    input.light_up = is_key_down(VK_UP);
    input.light_down = is_key_down(VK_DOWN);
    input.light_brighter = is_key_down(VK_PRIOR);
    input.light_dimmer = is_key_down(VK_NEXT);
    input.reset_light = is_key_down(VK_HOME);
    input.point_light_key = is_key_down('P');
    input.spot_light_key = is_key_down('O');
    input.shadow_preview_key = is_key_down('H');
    input.camera_depth_preview_key = is_key_down('J');
    input.hdr_debug_key = is_key_down('K');
    input.exposure_down = is_key_down('1');
    input.exposure_up = is_key_down('2');
    input.reset_exposure = is_key_down('3');
    input.tone_mapping_key = is_key_down('T');
    input.display_encoding_key = is_key_down('V');
    input.mouse_down = is_key_down(VK_LBUTTON);
    POINT cursor{};
    input.cursor_valid = GetCursorPos(&cursor) != FALSE;
    input.mouse_x = cursor.x;
    input.mouse_y = cursor.y;
    return input;
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param, LPARAM l_param)
{
    auto* state = reinterpret_cast<WindowState*>(GetWindowLongPtr(window, GWLP_USERDATA));
    if (message == WM_NCCREATE)
    {
        const auto* creation = reinterpret_cast<const CREATESTRUCT*>(l_param);
        state = static_cast<WindowState*>(creation->lpCreateParams);
        SetWindowLongPtr(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    switch (message)
    {
    case WM_SIZING:
        constrain_window_sizing(window, w_param, *reinterpret_cast<RECT*>(l_param),
            {static_cast<LONG>(window_width), static_cast<LONG>(window_height)});
        return TRUE;
    case WM_GETMINMAXINFO:
        constrain_window_limits(window, *reinterpret_cast<MINMAXINFO*>(l_param),
            {static_cast<LONG>(window_width), static_cast<LONG>(window_height)});
        return 0;
    case WM_SIZE:
        if (state != nullptr && state->renderer != nullptr)
        {
            try
            {
                state->renderer->resize(LOWORD(l_param), HIWORD(l_param));
            }
            catch (const std::exception& exception)
            {
                MessageBoxA(window, exception.what(), "Volumetrics Renderer resize failed", MB_ICONERROR | MB_OK);
                PostQuitMessage(1);
            }
        }
        return 0;
    case WM_DESTROY:
        if (state != nullptr) state->renderer = nullptr;
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProc(window, message, w_param, l_param);
    }
}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous_instance, PSTR command_line, int show_command)
{
    (void)previous_instance;
    (void)command_line;

    try
    {
        Renderer renderer;
        WindowState app_state;
        WindowOwner owned_window;
        const char class_name[] = "VolumetricsRendererWindow";

        WNDCLASSA window_class{};
        window_class.lpfnWndProc = window_proc;
        window_class.hInstance = instance;
        window_class.lpszClassName = class_name;
        window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);

        if (RegisterClassA(&window_class) == 0)
        {
            throw std::runtime_error("Failed to register window class.");
        }

        RECT window_rect{0, 0, static_cast<LONG>(window_width), static_cast<LONG>(window_height)};
        AdjustWindowRect(&window_rect, WS_OVERLAPPEDWINDOW, FALSE);

        HWND window = CreateWindowExA(
            0,
            class_name,
            "Volumetrics Renderer",
            WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            window_rect.right - window_rect.left,
            window_rect.bottom - window_rect.top,
            nullptr,
            nullptr,
            instance,
            &app_state);
        owned_window.handle = window;

        if (window == nullptr)
        {
            throw std::runtime_error("Failed to create window.");
        }

        renderer.initialize(window);
        app_state.renderer = &renderer;

        ShowWindow(window, show_command);

        using FrameClock = std::chrono::steady_clock;
        auto previous_frame_time = FrameClock::now();
        MSG message{};
        while (message.message != WM_QUIT)
        {
            if (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&message);
                DispatchMessage(&message);
            }
            else
            {
                const auto now = FrameClock::now();
                const float elapsed_seconds =
                    std::chrono::duration<float>(now - previous_frame_time).count();
                previous_frame_time = now;

                InputState input = poll_input();
                // Discard excess time after a long stall (e.g. a debugger stop).
                input.delta_seconds = (std::min)(elapsed_seconds, 0.1f);
                renderer.render(input);
            }
        }

        return static_cast<int>(message.wParam);
    }
    catch (const std::exception& exception)
    {
        MessageBoxA(nullptr, exception.what(), "Volumetrics Renderer failed", MB_ICONERROR | MB_OK);
        return 1;
    }
}
