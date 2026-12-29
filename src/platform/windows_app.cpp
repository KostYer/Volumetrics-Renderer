#include "renderer/renderer.h"
#include "platform/window_aspect.h"
#include "platform/control_panel.h"

#include <exception>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <future>
#include <utility>

using namespace vr;

namespace
{
bool is_key_down(int virtual_key)
{
    return (GetAsyncKeyState(virtual_key) & 0x8000) != 0;
}

struct FrameTiming
{
    using Clock = std::chrono::steady_clock;
    bool enabled = false;
    unsigned frames = 0;
    Clock::time_point start{};

    void record(HWND window)
    {
        if (!enabled || IsIconic(window)) return;
        const auto now = Clock::now();
        if (start == Clock::time_point{})
        {
            start = now;
            frames = 0;
            return;
        }
        ++frames;
        const double seconds = std::chrono::duration<double>(now - start).count();
        if (seconds < 0.5) return;

        char title[128];
        std::snprintf(title, sizeof(title), "Volumetrics Renderer | %.1f FPS | %.2f ms/frame | %u frames",
            frames / seconds, 1000.0 * seconds / frames, frames);
        SetWindowTextA(window, title);
        start = now;
        frames = 0;
    }
};

struct WindowState
{
    Renderer* renderer = nullptr;
    bool loading = true;
    bool close_requested = false;
    float pending_scroll_steps = 0.0f;
    HWND viewport = nullptr;
    ControlPanel panel;
    FrameTiming timing;
};

LRESULT CALLBACK viewport_proc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_LBUTTONDOWN) SetCapture(window);
    if (message == WM_LBUTTONUP && GetCapture() == window) ReleaseCapture();
    if (message == WM_ERASEBKGND) return 1;
    return DefWindowProcA(window, message, wp, lp);
}

void layout(HWND window, WindowState& state)
{
    state.timing.start = {};
    RECT area{};
    GetClientRect(window, &area);
    if (IsIconic(window) || !area.right || !area.bottom)
    {
        if (state.renderer) state.renderer->resize(0, 0);
        return;
    }
    const int available = std::max(1, int(area.right) - state.panel.width());
    const int w = std::min(available, MulDiv(area.bottom, window_width, window_height));
    const int h = std::max(1, MulDiv(w, window_height, window_width));
    MoveWindow(state.viewport, (available - w) / 2, (area.bottom - h) / 2, w, h, TRUE);
    state.panel.place(area.right, area.bottom);
    InvalidateRect(window, nullptr, FALSE);
    if (state.renderer) state.renderer->resize(w, h);
}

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
    InputState input = state.panel.take_input();
    const float scroll_steps = std::exchange(state.pending_scroll_steps, 0.0f);
    if (GetForegroundWindow() != window || GetCapture() == state.panel.handle()) return input;
    input.camera_scroll_steps = scroll_steps;
    input.forward = is_key_down('W');
    input.backward = is_key_down('S');
    input.right = is_key_down('D');
    input.left = is_key_down('A');
    input.up = is_key_down('E') || is_key_down(VK_SPACE);
    input.down = is_key_down('Q') || is_key_down(VK_CONTROL);
    input.fast_move = is_key_down(VK_SHIFT);
    input.reset_camera |= is_key_down('R');
    input.orbit_shot_key = is_key_down(VK_RETURN);
    input.culling_key |= is_key_down('C');
    input.desaturation_key |= is_key_down('G');
    input.light_left = is_key_down(VK_LEFT);
    input.light_right = is_key_down(VK_RIGHT);
    input.light_up = is_key_down(VK_UP);
    input.light_down = is_key_down(VK_DOWN);
    input.light_brighter = is_key_down(VK_PRIOR);
    input.light_dimmer = is_key_down(VK_NEXT);
    input.reset_light |= is_key_down(VK_HOME);
    input.ambient_brighter = is_key_down(VK_OEM_PLUS) || is_key_down(VK_ADD);
    input.ambient_dimmer = is_key_down(VK_OEM_MINUS) || is_key_down(VK_SUBTRACT);
    input.reset_ambient |= is_key_down('0') || is_key_down(VK_NUMPAD0);
    input.point_light_key |= is_key_down('P');
    input.bypass_orbit_shadows = is_key_down(VK_F11);
    input.spot_light_key |= is_key_down('O');
    input.shadow_preview_key |= is_key_down('H');
    input.camera_depth_preview_key |= is_key_down('J');
    input.hdr_debug_key |= is_key_down('K');
    input.ray_preview_key |= is_key_down('U');
    input.fog_interval_preview_key |= is_key_down('I');
    input.density_slice_key |= is_key_down('N');
    input.density_frequency_key |= is_key_down('F');
    input.density_octaves_key |= is_key_down('B');
    input.fog_animation_key |= is_key_down('M');
    input.reset_fog_animation |= is_key_down('L');
    input.fog_extinction_down = is_key_down(VK_F1);
    input.fog_extinction_up = is_key_down(VK_F2);
    input.fog_scattering_down = is_key_down(VK_F3);
    input.fog_scattering_up = is_key_down(VK_F4);
    input.reset_fog_optics |= is_key_down(VK_F5);
    input.fog_phase_down = is_key_down(VK_F6);
    input.fog_phase_up = is_key_down(VK_F7);
    input.fog_light_down = is_key_down(VK_F8);
    input.fog_light_up = is_key_down(VK_F9);
    input.density_slice_previous = is_key_down(VK_OEM_4); // [
    input.density_slice_next = is_key_down(VK_OEM_6); // ]
    input.exposure_down = is_key_down('1');
    input.exposure_up = is_key_down('2');
    input.reset_exposure |= is_key_down('3');
    input.tone_mapping_key |= is_key_down('T');
    input.display_encoding_key |= is_key_down('V');
    input.mouse_down = GetCapture() == state.viewport && is_key_down(VK_LBUTTON);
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
    case ControlPanel::toggle_timing_message:
        if (state && !state->loading)
        {
            state->timing = FrameTiming{!state->timing.enabled};
            state->panel.show_timing_state(state->timing.enabled);
            SetWindowTextA(window, state->timing.enabled ? "Volumetrics Renderer | Measuring..." : "Volumetrics Renderer");
        }
        return 0;
    case WM_SYSKEYUP:
        if (w_param == VK_F10) return 0;
        return DefWindowProc(window, message, w_param, l_param);
    case WM_SYSKEYDOWN: // Windows normally routes F10 to the menu.
    case WM_KEYDOWN:
        if (state && !state->loading && w_param == VK_F10)
        {
            if (!(l_param & (1L << 30)))
                SendMessage(window, ControlPanel::toggle_timing_message, 0, 0);
            return 0;
        }
        if (message == WM_SYSKEYDOWN) return DefWindowProc(window, message, w_param, l_param);
        if (state && !state->loading && w_param == VK_TAB && !(l_param & (1L << 30)))
            state->panel.toggle();
        return 0;
    case WM_MOUSEWHEEL:
        if (state != nullptr && !state->loading && GetForegroundWindow() == window)
        {
            POINT pt{static_cast<short>(LOWORD(l_param)), static_cast<short>(HIWORD(l_param))};
            const HWND target = WindowFromPoint(pt);
            if (target == state->panel.handle()) state->panel.scroll(GET_WHEEL_DELTA_WPARAM(w_param));
            if (target != state->viewport || GetCapture() == state->panel.handle()) return 0;
            // Retain fractional detents and combine events until the next frame.
            state->pending_scroll_steps += static_cast<float>(GET_WHEEL_DELTA_WPARAM(w_param))
                / static_cast<float>(WHEEL_DELTA);
        }
        return 0;
    case WM_KILLFOCUS:
        if (state && GetCapture() && (GetCapture() == state->viewport || GetCapture() == state->panel.handle()))
            ReleaseCapture();
        if (state != nullptr) state->pending_scroll_steps = 0.0f;
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        FillRect(dc, &paint.rcPaint, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        EndPaint(window, &paint);
        return 0;
    }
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
            {static_cast<LONG>(window_width), static_cast<LONG>(window_height)},
            state ? state->panel.width() : ControlPanel::expanded_width);
        return TRUE;
    case WM_GETMINMAXINFO:
        constrain_window_limits(window, *reinterpret_cast<MINMAXINFO*>(l_param),
            {static_cast<LONG>(window_width), static_cast<LONG>(window_height)},
            state ? state->panel.width() : ControlPanel::expanded_width);
        return 0;
    case ControlPanel::layout_message:
    case WM_SIZE:
        if (state != nullptr && state->renderer != nullptr)
        {
            try
            {
                layout(window, *state);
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
        window_class.hbrBackground = nullptr;

        if (RegisterClassA(&window_class) == 0)
        {
            throw std::runtime_error("Failed to register window class.");
        }

        window_class.lpfnWndProc = viewport_proc;
        window_class.lpszClassName = "VRViewport";
        if (!RegisterClassA(&window_class)) throw std::runtime_error("Failed to register viewport.");
        RECT window_rect{0, 0, static_cast<LONG>(window_width) + ControlPanel::expanded_width, static_cast<LONG>(window_height)};
        AdjustWindowRect(&window_rect, WS_OVERLAPPEDWINDOW, FALSE);

        HWND window = CreateWindowExA(
            0,
            class_name,
            "Volumetrics Renderer - Loading scene...",
            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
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

        app_state.viewport = CreateWindowExA(0, "VRViewport", "Scene", WS_CHILD | WS_VISIBLE,
            0, 0, window_width, window_height, window, nullptr, instance, nullptr);
        if (!app_state.viewport) throw std::runtime_error("Failed to create viewport.");
        app_state.panel.create(window, instance);
        layout(window, app_state);
        // Only the worker touches Renderer until future.get() synchronizes it.
        // Keep the window hidden but pump messages: DXGI may itself SendMessage to
        // this thread, so blocking here on a join would risk a deadlock.
        auto initialization = std::async(std::launch::async, [&renderer, viewport = app_state.viewport] {
            renderer.initialize(viewport);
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
        layout(window, app_state);
        renderer.render_first_frame();
        app_state.panel.sync(renderer.panel_values());
        SetWindowTextA(window, "Volumetrics Renderer");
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
                renderer.render(input);
                app_state.timing.record(window);
                app_state.panel.sync(renderer.panel_values());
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
