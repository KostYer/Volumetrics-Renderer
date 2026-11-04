#pragma once

#include <windows.h>

namespace vr
{
// Constrain the client area, excluding the title bar and resize borders.
void constrain_window_sizing(HWND window, WPARAM edge, RECT& proposed, SIZE aspect);
void constrain_window_limits(HWND window, MINMAXINFO& limits, SIZE aspect);
}
