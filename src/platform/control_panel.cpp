#include "platform/control_panel.h"
#include <windowsx.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <span>
#include <stdexcept>
#include <utility>

namespace vr
{
namespace
{
constexpr int top = 84, row_height = 46, left = 16, right = ControlPanel::expanded_width - 16;
constexpr COLORREF bg = RGB(23, 28, 36), card = RGB(36, 44, 55), muted = RGB(165, 181, 199);
constexpr COLORREF ink = RGB(238, 242, 248), accent = RGB(255, 192, 111);
using Values = PanelValues;
struct Row
{
    const char* text;
    bool InputState::* action = nullptr;
    bool Values::* enabled = nullptr;
    float Values::* value = nullptr;
    std::optional<float> PanelEdits::* edit = nullptr;
    float low = 0, high = 0, steps = 0;
    const char* format = "%.2f";
    UINT window_message = 0;
};

constexpr Row fog[]{
    {"Tree canopy view", &InputState::canopy_view},
    {"Fine fog shadows", &InputState::toggle_fine_fog_shadows, &Values::fine_fog_shadows},
    {"Shadow suppression", &InputState::toggle_shadow_suppression, &Values::shadow_suppression},
    {"Additive shafts", &InputState::toggle_additive_shafts, &Values::additive_shafts},
    {"Adaptive shaft steps", &InputState::toggle_adaptive_shafts, &Values::adaptive_shafts},
    {"Shaft softness", {}, {}, &Values::shaft_softness, &PanelEdits::shaft_softness, 0, 16, 160, "%.1f"},
    {"Shaft warmth", {}, {}, &Values::shaft_warmth, &PanelEdits::shaft_warmth, 0, 1, 100},
    {"Shaft gain", {}, {}, &Values::shaft_gain, &PanelEdits::shaft_gain, 0, 8, 160},
    {"Extinction", {}, {}, &Values::extinction, &PanelEdits::extinction, 0, .4f, 400, "%.3f"},
    {"Scattering albedo", {}, {}, &Values::albedo, &PanelEdits::albedo, 0, 1, 100},
    {"Phase  /  g", {}, {}, &Values::phase, &PanelEdits::phase, -.8f, .8f, 160},
    {"Light gain", {}, {}, &Values::gain, &PanelEdits::gain, 0, 48, 480, "%.1f"},
    {"Reset fog optics", &InputState::reset_fog_optics},
    {"Density", &InputState::density_frequency_key},
    {"Noise octaves", &InputState::density_octaves_key},
    {"Animate density", &InputState::fog_animation_key, &Values::animation},
    {"Reset drift", &InputState::reset_fog_animation}
};
constexpr auto simple_shafts_fog = [] {
    auto rows = std::to_array(fog);
    rows[0] = {"Fog box depth", &InputState::toggle_double_fog_depth, &Values::double_fog_depth};
    return rows;
}();
constexpr Row light[]{
    {"Azimuth", {}, {}, &Values::azimuth, &PanelEdits::azimuth, -180, 180, 360, "%.0f deg"},
    {"Elevation", {}, {}, &Values::elevation, &PanelEdits::elevation, -89, 89, 178, "%.0f deg"},
    {"Sun intensity", {}, {}, &Values::intensity, &PanelEdits::intensity, 0, 4, 400},
    {"Reset directional light", &InputState::reset_light},
    {"Ambient fill", {}, {}, &Values::ambient, &PanelEdits::ambient, 0, 4, 400},
    {"Reset ambient", &InputState::reset_ambient},
    {"Point light", &InputState::point_light_key, &Values::point},
    {"Spotlight", &InputState::spot_light_key, &Values::spot}
};
constexpr Row view[]{
    {"Start animation", &InputState::start_orbit_shot},
    {"Far clip", {}, {}, &Values::far_plane, &PanelEdits::far_plane, 1, 10000, 400, "%.1f"},
    {"Exposure", {}, {}, &Values::exposure, &PanelEdits::exposure, -8, 8, 320, "%+.2f EV"},
    {"Reset exposure", &InputState::reset_exposure},
    {"Tone mapping", &InputState::tone_mapping_key, &Values::tone},
    {"sRGB output", &InputState::display_encoding_key, &Values::encoding},
    {"Grayscale", &InputState::desaturation_key, &Values::grayscale},
    {"Back-face culling", &InputState::culling_key, &Values::culling},
    {"Reset camera", &InputState::reset_camera}
};
constexpr Row debug[]{
    {.text = "Frame timing (F10)", .window_message = ControlPanel::toggle_timing_message},
    {"Density slice", &InputState::density_slice_key, &Values::slices},
    {"Slice Z", {}, {}, {}, {}, 0, density_texture_size - 1, density_texture_size - 1, "%.0f"},
    {"Shadow map", &InputState::shadow_preview_key, &Values::shadow},
    {"Camera depth", &InputState::camera_depth_preview_key, &Values::depth},
    {"Fog transmission", &InputState::fog_interval_preview_key, &Values::transmission},
    {"View rays", &InputState::ray_preview_key, &Values::rays},
    {"HDR highlights", &InputState::hdr_debug_key, &Values::hdr}
};
constexpr const char* tabs[]{"Fog", "Light", "View", "Debug"};
constexpr std::span<const Row> pages[]{fog, light, view, debug};
constexpr int tab_width = (right - left) / 4;

std::span<const Row> visible_rows(int tab, const Values& values)
{
    auto rows = pages[tab];
    if (rows.front().action == &InputState::canopy_view)
    {
        if (values.global_fog) rows = rows.first(rows.size() - 4); // No noise or drift controls.
        if (values.fog_depth_available) return simple_shafts_fog;
        if (!values.canopy_available) return rows.subspan(1);
    }
    if (rows.front().action == &InputState::start_orbit_shot && !values.orbit_shot_available)
        return rows.subspan(1);
    return rows;
}

void fill(HDC dc, RECT area, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
void text(HDC dc, RECT area, const char* label, COLORREF color, UINT align = DT_LEFT)
{
    SetTextColor(dc, color);
    DrawTextA(dc, label, -1, &area, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
}
}

void ControlPanel::create(HWND parent, HINSTANCE instance)
{
    WNDCLASSA wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = "VRControls";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClassA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Cannot register control panel");
    window_ = CreateWindowExA(0, wc.lpszClassName, "Renderer controls", WS_CHILD | WS_VISIBLE,
        0, 0, 0, 0, parent, nullptr, instance, this);
    if (!window_) throw std::runtime_error("Cannot create control panel");
    font_ = CreateFontA(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    heading_ = CreateFontA(-18, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
}

void ControlPanel::place(int edge, int height)
{
    MoveWindow(window_, edge - width(), 0, width(), height, TRUE);
    clamp_scroll();
}

void ControlPanel::toggle()
{
    if (GetCapture() == window_) ReleaseCapture();
    collapsed_ = !collapsed_;
    SendMessage(GetParent(window_), layout_message, 0, 0);
    InvalidateRect(window_, nullptr, FALSE);
}

void ControlPanel::clamp_scroll()
{
    RECT area{};
    GetClientRect(window_, &area);
    const int content = top + static_cast<int>(visible_rows(tab_, values_).size()) * row_height + 8;
    scroll_ = std::clamp(scroll_, 0, std::max(0, content - static_cast<int>(area.bottom)));
    InvalidateRect(window_, nullptr, FALSE);
}

void ControlPanel::scroll(int delta)
{
    if (collapsed_ || dragging_ >= 0) return;
    scroll_ -= MulDiv(delta, row_height, WHEEL_DELTA);
    clamp_scroll();
}

void ControlPanel::sync(const PanelValues& values)
{
    if (values_ == values) return;
    values_ = values;
    InvalidateRect(window_, nullptr, FALSE);
}

void ControlPanel::show_timing_state(bool enabled)
{
    timing_enabled_ = enabled;
    InvalidateRect(window_, nullptr, FALSE);
}

InputState ControlPanel::take_input()
{
    return std::exchange(pending_, InputState{});
}

void ControlPanel::click(int x, int y)
{
    if (collapsed_ || (y < 44 && x >= right - 32)) { toggle(); return; }
    if (x < left || x > right) return;
    if (y >= 44 && y < top)
    {
        tab_ = std::min(3, (x - left) / tab_width);
        scroll_ = 0;
        InvalidateRect(window_, nullptr, FALSE);
        return;
    }
    if (y < top) return;
    const int index = (y - top + scroll_) / row_height;
    const auto rows = visible_rows(tab_, values_);
    if (index >= static_cast<int>(rows.size())) return;
    const Row& row = rows[index];
    if (row.window_message) SendMessage(GetParent(window_), row.window_message, 0, 0);
    else if (row.action) pending_.*row.action = true;
    else
    {
        dragging_ = index;
        SetCapture(window_);
        drag(x);
    }
}

void ControlPanel::drag(int x)
{
    const Row& row = visible_rows(tab_, values_)[dragging_];
    const float t = std::clamp(float(x - left) / (right - left), 0.0f, 1.0f);
    const float fraction = std::round(t * row.steps) / row.steps;
    const float value = row.value == &Values::far_plane
        ? row.low * std::pow(row.high / row.low, fraction)
        : std::lerp(row.low, row.high, fraction);
    if (row.edit) pending_.edits.*row.edit = value;
    else pending_.edits.slice = static_cast<unsigned>(std::lround(value));
}

void ControlPanel::paint()
{
    PAINTSTRUCT ps{};
    HDC target = BeginPaint(window_, &ps);
    RECT area{};
    GetClientRect(window_, &area);
    HDC dc = CreateCompatibleDC(target);
    HBITMAP buffer = CreateCompatibleBitmap(target, area.right, area.bottom);
    const auto old_bitmap = SelectObject(dc, buffer);
    const auto old_font = SelectObject(dc, heading_);
    SetBkMode(dc, TRANSPARENT);
    fill(dc, area, bg);
    if (collapsed_)
    {
        text(dc, {0, 0, rail_width, 44}, "<", accent, DT_CENTER);
    }
    else
    {
        text(dc, {left, 0, right, 44}, "Scene controls", ink);
        text(dc, {right - 32, 0, right, 44}, ">", accent, DT_CENTER);
        SelectObject(dc, font_);
        for (int i = 0; i < 4; ++i)
        {
            const int x = left + i * tab_width;
            RECT tab{x, 44, x + tab_width, top - 8};
            fill(dc, tab, i == tab_ ? accent : card);
            text(dc, tab, tabs[i], i == tab_ ? bg : muted, DT_CENTER);
        }
        IntersectClipRect(dc, 0, top, area.right, area.bottom);
        int y = top - scroll_;
        const auto rows = visible_rows(tab_, values_);
        for (const Row& row : rows)
        {
            char label[40]{};
            if (!row.action && !row.window_message)
            {
                const float v = row.value ? values_.*row.value : static_cast<float>(values_.slice);
                const float fraction = row.value == &Values::far_plane
                    ? std::log(v / row.low) / std::log(row.high / row.low)
                    : (v - row.low) / (row.high - row.low);
                const int x = left + static_cast<int>(std::lround((right - left) * fraction));
                std::snprintf(label, sizeof(label), row.format, static_cast<double>(v));
                text(dc, {left, y, right, y + 24}, row.text, ink);
                text(dc, {left, y, right, y + 24}, label, accent, DT_RIGHT);
                fill(dc, {left, y + 30, right, y + 34}, card);
                fill(dc, {left, y + 30, x, y + 34}, accent);
                fill(dc, {x - 3, y + 25, x + 3, y + 39}, ink);
            }
            else
            {
                fill(dc, {left, y + 4, right, y + 40}, card);
                RECT line{left + 10, y + 4, right - 10, y + 40};
                text(dc, line, row.text, ink);
                if (row.enabled || row.window_message == toggle_timing_message)
                {
                    const bool on = row.enabled ? values_.*row.enabled : timing_enabled_;
                    const char* state = row.action == &InputState::toggle_double_fog_depth
                        ? (on ? "2x" : "1x") : (on ? "ON" : "OFF");
                    text(dc, line, state, on ? accent : muted, DT_RIGHT);
                }
                else if (row.action == &InputState::density_frequency_key)
                {
                    if (values_.frequency) std::snprintf(label, sizeof(label), "Noise %u  >", values_.frequency);
                    text(dc, line, values_.frequency ? label : "Uniform  >", accent, DT_RIGHT);
                }
                else if (row.action == &InputState::density_octaves_key)
                    text(dc, line, values_.octaves == 1 ? "1  >" : "2  >", accent, DT_RIGHT);
                else if (row.action == &InputState::canopy_view)
                    text(dc, line, "Apply", accent, DT_RIGHT);
                else if (row.action == &InputState::start_orbit_shot)
                    text(dc, line, "Enter", accent, DT_RIGHT);
                else text(dc, line, "Reset", muted, DT_RIGHT);
            }
            y += row_height;
        }
        const int content = static_cast<int>(rows.size()) * row_height + 8;
        const int visible = area.bottom - top;
        if (visible > 0 && visible < content)
        {
            const int start = top + scroll_ * visible / content;
            fill(dc, {width() - 6, start, width() - 3, start + visible * visible / content}, muted);
        }
    }
    BitBlt(target, 0, 0, area.right, area.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_font);
    SelectObject(dc, old_bitmap);
    DeleteObject(buffer);
    DeleteDC(dc);
    EndPaint(window_, &ps);
}

LRESULT CALLBACK ControlPanel::proc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
    auto* self = reinterpret_cast<ControlPanel*>(GetWindowLongPtr(window, GWLP_USERDATA));
    if (message == WM_NCCREATE)
    {
        self = static_cast<ControlPanel*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtr(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (!self) return DefWindowProcA(window, message, wp, lp);
    switch (message)
    {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: self->paint(); return 0;
    case WM_MOUSEWHEEL: self->scroll(GET_WHEEL_DELTA_WPARAM(wp)); return 0;
    case WM_LBUTTONDOWN:
        self->click(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        return 0;
    case WM_MOUSEMOVE:
        if (self->dragging_ >= 0) self->drag(GET_X_LPARAM(lp));
        return 0;
    case WM_LBUTTONUP:
        if (self->dragging_ >= 0) self->drag(GET_X_LPARAM(lp));
        if (GetCapture() == window) ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED: self->dragging_ = -1; return 0;
    case WM_DESTROY:
        DeleteObject(self->font_);
        DeleteObject(self->heading_);
        return 0;
    }
    return DefWindowProcA(window, message, wp, lp);
}
}