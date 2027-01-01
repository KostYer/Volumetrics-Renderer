#pragma once

#include "math/transforms.h"
#include "scene/input_state.h"
#include "scene/material.h"
#include "scene/light.h"
#include <vector>
#include <cstddef>
#include <cstdint>

namespace vr
{
struct ImportedScene;
struct SceneDefaults;

struct SceneObject
{
    std::size_t mesh_index = 0;
    std::size_t material_index = 0;
    ObjectTransform transform{};
    Mat4 placement{{{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}};
    Mat4 model_matrix() const { return multiply(make_model_matrix(transform), placement); }
    double spin_radians_per_second = 0;
};

class Scene
{
public:
    void set_imported_geometry(const ImportedScene& imported, float aspect_ratio);
    void apply_defaults(const SceneDefaults& defaults);
    void configure_orbit(const ImportedScene& imported);
    static constexpr float orbit_tilt_degrees = 34.0f;
    const std::vector<std::size_t>& orbit_blocks() const { return orbit_blocks_; }
    void update(const InputState& input);
    const std::vector<SceneObject>& objects() const { return objects_; }
    const std::vector<Material>& materials() const { return materials_; }
    const CameraFrame& camera_frame() const { return camera_frame_; }
    const DirectionalLight& directional_light() const { return directional_light_; }
    const PointLight& point_light() const { return point_light_; }
    const SpotLight& spot_light() const { return spot_light_; }
    float ambient_light_intensity() const { return ambient_light_intensity_; }
    bool back_face_culling_enabled() const { return is_back_face_culling_enabled_; }
    bool desaturation_enabled() const { return is_desaturation_enabled_; }
    float exposure_stops() const { return exposure_stops_; }
    bool tone_mapping_enabled() const { return is_tone_mapping_enabled_; }
    bool display_encoding_enabled() const { return is_display_encoding_enabled_; }

private:
    void update_camera_from_input(const InputState& input);
    void update_orbit_shot(const InputState& input);
    void update_light_from_input(const InputState& input);
    DirectionalLight directional_light_{};
    DirectionalLight default_directional_light_{};
    float ambient_light_intensity_ = 1.0f; // Multiplier for the existing ambient RGB tint.
    PointLight point_light_{};
    bool was_point_light_key_down_ = false;
    SpotLight spot_light_{};
    bool was_spot_light_key_down_ = false;
    CameraFrame camera_frame_{};
    std::vector<SceneObject> objects_;
    std::vector<Material> materials_;
    std::vector<std::size_t> orbit_blocks_;
    double orbit_seconds_ = 0.0;
    double shot_seconds_ = -1.0; // Negative returns control to free flight.
    bool was_orbit_shot_key_down_ = false;
    float reset_camera_position_[3] = {0.0f, 0.0f, -0.35f};
    float reset_camera_yaw_radians_ = 0.0f;
    float reset_camera_pitch_radians_ = 0.0f;
    float camera_position_[3] = {0.0f, 0.0f, -0.35f};
    float camera_yaw_radians_ = 0.0f;
    float camera_pitch_radians_ = 0.0f;
    int previous_mouse_x_ = 0;
    int previous_mouse_y_ = 0;
    bool is_camera_drag_active_ = false;
    bool is_back_face_culling_enabled_ = true;
    bool was_c_key_down_ = false;
    bool is_desaturation_enabled_ = false;
    bool was_desaturation_key_down_ = false;
    float exposure_stops_ = 0.0f;
    bool is_tone_mapping_enabled_ = true;
    bool was_tone_mapping_key_down_ = false;
    bool is_display_encoding_enabled_ = true;
    bool was_display_encoding_key_down_ = false;
    
    float near_plane_ = 0.1f;
    float reset_far_plane_ = 100.0f;
    float far_plane_ = reset_far_plane_;
    //float projection_scale_ = 2.15f;
    float vertical_fov_degrees_ = 50.0f;
    float camera_move_speed_ = 12.1f;
};
}
