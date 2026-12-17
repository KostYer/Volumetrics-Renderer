#pragma once

#include <windows.h>

namespace vr
{
// Constrain the client area, excluding the title bar and resize borders.
void constrain_window_sizing(HWND window, WPARAM edge, RECT& proposed, SIZE aspect, LONG sidebar = 0);
void constrain_window_limits(HWND window, MINMAXINFO& limits, SIZE aspect, LONG sidebar = 0);
}
