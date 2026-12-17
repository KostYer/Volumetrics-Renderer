#include "platform/window_aspect.h"

#include <algorithm>

namespace vr
{
namespace
{
SIZE frame_padding(HWND window)
{
    RECT frame{};
    AdjustWindowRectEx(&frame, static_cast<DWORD>(GetWindowLongPtr(window, GWL_STYLE)),
        GetMenu(window) != nullptr, static_cast<DWORD>(GetWindowLongPtr(window, GWL_EXSTYLE)));
    return {frame.right - frame.left, frame.bottom - frame.top};
}
}

void constrain_window_sizing(HWND window, WPARAM edge, RECT& proposed, SIZE aspect, LONG sidebar)
{
    SIZE padding = frame_padding(window);
    padding.cx += sidebar;
    LONG width = std::max(320L, proposed.right - proposed.left - padding.cx);
    LONG height = std::max<LONG>(MulDiv(320, aspect.cy, aspect.cx),
        proposed.bottom - proposed.top - padding.cy);

    if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM)
        width = MulDiv(height, aspect.cx, aspect.cy);
    else
        height = MulDiv(width, aspect.cy, aspect.cx);

    // Keep the opposite edge/corner fixed while correcting the dragged rectangle.
    if (edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT)
        proposed.left = proposed.right - width - padding.cx;
    else
        proposed.right = proposed.left + width + padding.cx;

    if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT)
        proposed.top = proposed.bottom - height - padding.cy;
    else
        proposed.bottom = proposed.top + height + padding.cy;
}

void constrain_window_limits(HWND window, MINMAXINFO& limits, SIZE aspect, LONG sidebar)
{
    SIZE padding = frame_padding(window);
    padding.cx += sidebar;
    limits.ptMinTrackSize = {320 + padding.cx, MulDiv(320, aspect.cy, aspect.cx) + padding.cy};

    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return;

    const LONG available_width = monitor.rcWork.right - monitor.rcWork.left;
    const LONG available_height = monitor.rcWork.bottom - monitor.rcWork.top;
    LONG width = std::max(1L, available_width - padding.cx);
    LONG height = MulDiv(width, aspect.cy, aspect.cx);
    if (height > available_height - padding.cy)
    {
        height = std::max(1L, available_height - padding.cy);
        width = MulDiv(height, aspect.cx, aspect.cy);
    }
    // Maximize to the largest fitting aspect-correct client area, centered in the work area.
    limits.ptMaxSize = {width + padding.cx, height + padding.cy};
    limits.ptMaxPosition = {
        monitor.rcWork.left - monitor.rcMonitor.left + (available_width - limits.ptMaxSize.x) / 2,
        monitor.rcWork.top - monitor.rcMonitor.top + (available_height - limits.ptMaxSize.y) / 2};
}
}
