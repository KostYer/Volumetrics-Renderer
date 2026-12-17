#include "platform/window_aspect.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void check_aspect(LONG width, LONG height)
{
    require(width > 0 && height > 0 && std::abs(height - width * 9.0 / 16.0) <= 0.6,
        "Client area lost the 16:9 aspect ratio");
}
}

int main()
{
    const HINSTANCE instance = GetModuleHandle(nullptr);
    WNDCLASSA window_class{};
    window_class.lpfnWndProc = DefWindowProcA;
    window_class.hInstance = instance;
    window_class.lpszClassName = "WindowAspectTests";
    if (!RegisterClassA(&window_class)) return 1;
    HWND window = CreateWindowExA(0, window_class.lpszClassName, "Aspect test",
        WS_OVERLAPPEDWINDOW, 100, 100, 976, 579, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    int result = 0;
    try
    {
        RECT frame{};
        require(AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0), "Frame query failed");
        const LONG padding_x = frame.right - frame.left;
        const LONG padding_y = frame.bottom - frame.top;
        // Include very wide, very tall, and smaller-than-minimum proposals for all eight handles.
        const RECT proposals[] = {{100, 100, 1400, 300}, {100, 100, 400, 1000}, {100, 100, 130, 140}};
        for (const RECT& original : proposals)
        {
            for (WPARAM edge = WMSZ_LEFT; edge <= WMSZ_BOTTOMRIGHT; ++edge)
            {
                RECT adjusted = original;
                RECT docked = original;
                vr::constrain_window_sizing(window, edge, docked, {16, 9}, 300);
                check_aspect(docked.right - docked.left - padding_x - 300,
                    docked.bottom - docked.top - padding_y);
                vr::constrain_window_sizing(window, edge, adjusted, {16, 9});
                check_aspect(adjusted.right - adjusted.left - padding_x,
                    adjusted.bottom - adjusted.top - padding_y);
                require(adjusted.right - adjusted.left - padding_x >= 320, "Minimum width lost");
                const bool left = edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT;
                const bool top = edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT;
                require((left ? adjusted.right == original.right : adjusted.left == original.left) &&
                    (top ? adjusted.bottom == original.bottom : adjusted.top == original.top),
                    "Resize moved the opposite anchor");
                require(SetWindowPos(window, nullptr, adjusted.left, adjusted.top,
                    adjusted.right - adjusted.left, adjusted.bottom - adjusted.top,
                    SWP_NOZORDER | SWP_NOACTIVATE), "Hidden resize failed");
                RECT client{};
                require(GetClientRect(window, &client), "Client query failed");
                check_aspect(client.right, client.bottom);
            }
        }
        MINMAXINFO limits{};
        vr::constrain_window_limits(window, limits, {16, 9});
        check_aspect(limits.ptMaxSize.x - padding_x, limits.ptMaxSize.y - padding_y);
        check_aspect(limits.ptMinTrackSize.x - padding_x, limits.ptMinTrackSize.y - padding_y);
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        require(GetMonitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor),
            "Monitor query failed");
        require(limits.ptMaxSize.x <= monitor.rcWork.right - monitor.rcWork.left &&
            limits.ptMaxSize.y <= monitor.rcWork.bottom - monitor.rcWork.top,
            "Maximized size exceeds monitor work area");
        std::cout << "All eight resize handles, anchors, minimum size, actual client sizes and maximize limits passed.\n";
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
