#pragma once

#include "renderer/renderer.h"
#include <optional>

namespace vr
{
class ControlPanel
{
public:
    static constexpr int expanded_width = 300, rail_width = 36;
    static constexpr UINT layout_message = WM_APP + 1;
    void create(HWND parent, HINSTANCE instance);
    int width() const { return collapsed_ ? rail_width : expanded_width; }
    void place(int right, int height);
    void toggle();
    void scroll(int delta);
    void sync(const PanelValues& values);
    InputState take_input();
    HWND handle() const { return window_; }

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    void paint();
    void click(int x, int y);
    void drag(int x);
    void clamp_scroll();
    HWND window_ = nullptr;
    HFONT font_ = nullptr, heading_ = nullptr;
    bool collapsed_ = false;
    int tab_ = 0, scroll_ = 0, dragging_ = -1;
    PanelValues values_{};
    InputState pending_{};
};
}