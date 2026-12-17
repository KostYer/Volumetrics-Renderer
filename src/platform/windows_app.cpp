#include "renderer/renderer.h"
#include "platform/window_aspect.h"

#include <exception>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <future>
#include <utility>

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
    bool loading = true;
    bool close_requested = false;
    float pending_scroll_steps = 0.0f;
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

InputState poll_input(HWND window, WindowState& state)
{
    InputState input{};
    const float scroll_steps = std::exchange(state.pending_scroll_steps, 0.0f);
    if (GetForegroundWindow() != window) return input;
    input.camera_scroll_steps = scroll_steps;
    input.forward = is_key_down('W');
    input.backward = is_key_down('S');
    input.right = is_key_down('D');
    input.left = is_key_down('A');
    input.up = is_key_down('E') || is_key_down(VK_SPACE);
    input.down = is_key_down('Q') || is_key_down(VK_CONTROL);
    input.fast_move = is_key_down(VK_SHIFT);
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
    input.ambient_brighter = is_key_down(VK_OEM_PLUS) || is_key_down(VK_ADD);
    input.ambient_dimmer = is_key_down(VK_OEM_MINUS) || is_key_down(VK_SUBTRACT);
    input.reset_ambient = is_key_down('0') || is_key_down(VK_NUMPAD0);
    input.point_light_key = is_key_down('P');
    input.spot_light_key = is_key_down('O');
    input.shadow_preview_key = is_key_down('H');
    input.camera_depth_preview_key = is_key_down('J');
    input.hdr_debug_key = is_key_down('K');
    input.ray_preview_key = is_key_down('U');
    input.fog_interval_preview_key = is_key_down('I');
    input.density_slice_key = is_key_down('N');
    input.density_frequency_key = is_key_down('F');
    input.density_octaves_key = is_key_down('B');
    input.fog_animation_key = is_key_down('M');
    input.reset_fog_animation = is_key_down('L');
    input.fog_extinction_down = is_key_down(VK_F1);
    input.fog_extinction_up = is_key_down(VK_F2);
    input.fog_scattering_down = is_key_down(VK_F3);
    input.fog_scattering_up = is_key_down(VK_F4);
    input.reset_fog_optics = is_key_down(VK_F5);
    input.fog_phase_down = is_key_down(VK_F6);
    input.fog_phase_up = is_key_down(VK_F7);
    input.fog_light_down = is_key_down(VK_F8);
    input.fog_light_up = is_key_down(VK_F9);
    input.shaft_experiment_key = is_key_down(VK_F10);
    input.spot_shadow_key = is_key_down(VK_F11);
    input.density_slice_previous = is_key_down(VK_OEM_4); // [
    input.density_slice_next = is_key_down(VK_OEM_6); // ]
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
    case WM_MOUSEWHEEL:
        if (state != nullptr && !state->loading && GetForegroundWindow() == window)
        {
            // Retain fractional detents and combine events until the next frame.
            state->pending_scroll_steps += static_cast<float>(GET_WHEEL_DELTA_WPARAM(w_param))
                / static_cast<float>(WHEEL_DELTA);
        }
        return 0;
    case WM_KILLFOCUS:
        if (state != nullptr) state->pending_scroll_steps = 0.0f;
        return 0;
    case WM_ERASEBKGND:
        // DirectX owns the client area; never flash a GDI background over it.
        return 1;
    case WM_CLOSE:
        if (state != nullptr && state->loading)
        {
            // The initializer still owns resources associated with this HWND.
            // Hide immediately, but retain the HWND until that job has finished.
            state->close_requested = true;
            ShowWindow(window, SW_HIDE);
            return 0;
        }
        return DefWindowProc(window, message, w_param, l_param);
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
        Renderer renderer(true); // Use the selected scene's authored lighting setup.
        WindowState app_state;
        WindowOwner owned_window;
        const char class_name[] = "VolumetricsRendererWindow";

        WNDCLASSA window_class{};
        window_class.lpfnWndProc = window_proc;
        window_class.hInstance = instance;
        window_class.lpszClassName = class_name;
        window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
        window_class.hbrBackground = nullptr;

        if (RegisterClassA(&window_class) == 0)
        {
            throw std::runtime_error("Failed to register window class.");
        }

        RECT window_rect{0, 0, static_cast<LONG>(window_width), static_cast<LONG>(window_height)};
        AdjustWindowRect(&window_rect, WS_OVERLAPPEDWINDOW, FALSE);

        HWND window = CreateWindowExA(
            0,
            class_name,
            "Volumetrics Renderer - Loading scene...",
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

        // Only the worker touches Renderer until future.get() synchronizes it.
        // Keep the window hidden but pump messages: DXGI may itself SendMessage to
        // this thread, so blocking here on a join would risk a deadlock.
        auto initialization = std::async(std::launch::async, [&renderer, window] {
            renderer.initialize(window);
        });
        int startup_exit_code = 0;
        while (initialization.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
        {
            MSG startup_message{};
            while (PeekMessage(&startup_message, nullptr, 0, 0, PM_REMOVE))
            {
                if (startup_message.message == WM_QUIT)
                {
                    app_state.close_requested = true;
                    startup_exit_code = static_cast<int>(startup_message.wParam);
                }
                else
                {
                    TranslateMessage(&startup_message);
                    DispatchMessage(&startup_message);
                }
            }
            MsgWaitForMultipleObjectsEx(0, nullptr, 16, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
        try { initialization.get(); }
        catch (...)
        {
            if (!app_state.close_requested) throw;
            return startup_exit_code;
        }
        if (app_state.close_requested) return startup_exit_code;

        app_state.loading = false;
        app_state.renderer = &renderer;
        // WM_SIZE deliberately did not access Renderer during initialization.
        // Apply the final client size, including a resize/minimize during loading.
        RECT client{};
        GetClientRect(window, &client);
        renderer.resize(static_cast<UINT>(client.right), static_cast<UINT>(client.bottom));
        renderer.render_first_frame();
        SetWindowTextA(window, renderer.shaft_experiment_title());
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

                InputState input = poll_input(window, app_state);
                // Discard excess time after a long stall (e.g. a debugger stop).
                input.delta_seconds = (std::min)(elapsed_seconds, 0.1f);
                const auto previous_mode = renderer.shaft_experiment_mode();
                renderer.render(input);
                if (previous_mode != renderer.shaft_experiment_mode())
                    SetWindowTextA(window, renderer.shaft_experiment_title());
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
