#pragma once

#include <optional>

namespace vr
{
// Absolute edits are consumed once, unlike held shortcut keys.
struct PanelEdits
{
    std::optional<float> extinction, albedo, phase, gain, shaft_softness;
    std::optional<float> shaft_warmth, shaft_gain;
    std::optional<float> azimuth, elevation, intensity, ambient, exposure, far_plane;
    std::optional<unsigned> slice;
};

// Per-frame controls and elapsed time; no Windows or GPU dependencies in scene logic.
struct InputState
{
    float delta_seconds = 0.0f;
    bool forward = false, backward = false, right = false, left = false;
    bool up = false, down = false, reset_camera = false;
    bool orbit_shot_key = false;
    bool start_orbit_shot = false; // One-shot panel action.
    bool fast_move = false;
    float camera_scroll_steps = 0.0f; // Signed wheel detents consumed once per frame.
    bool culling_key = false;
    bool desaturation_key = false;
    bool light_left = false, light_right = false, light_up = false, light_down = false;
    bool light_brighter = false, light_dimmer = false, reset_light = false;
    bool ambient_brighter = false, ambient_dimmer = false, reset_ambient = false;
    bool point_light_key = false;
    bool bypass_orbit_shadows = false;
    bool spot_light_key = false;
    bool shadow_preview_key = false;
    bool camera_depth_preview_key = false;
    bool hdr_debug_key = false;
    bool ray_preview_key = false;
    bool fog_interval_preview_key = false;
    bool density_slice_key = false;
    bool density_frequency_key = false;
    bool density_octaves_key = false;
    bool fog_animation_key = false;
    bool reset_fog_animation = false;
    bool fog_extinction_down = false, fog_extinction_up = false;
    bool fog_scattering_down = false, fog_scattering_up = false;
    bool fog_phase_down = false, fog_phase_up = false;
    bool fog_light_down = false, fog_light_up = false;
    bool reset_fog_optics = false;
    bool toggle_additive_shafts = false; // One-shot panel action.
    bool canopy_view = false, toggle_fine_fog_shadows = false;
    bool toggle_shadow_suppression = false;
    bool toggle_double_fog_depth = false;
    bool toggle_adaptive_shafts = false;
    bool density_slice_previous = false, density_slice_next = false;
    bool exposure_down = false, exposure_up = false, reset_exposure = false;
    bool tone_mapping_key = false;
    bool display_encoding_key = false;
    bool mouse_down = false, cursor_valid = false;
    int mouse_x = 0, mouse_y = 0;
    PanelEdits edits;
};
}
