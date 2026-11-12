#pragma once

#include "math/transforms.h"
#include "scene/input_state.h"
#include <vector>
#include <cstddef>
#include <cstdint>

namespace vr
{
struct SceneObject
{
    std::size_t mesh_index = 0;
    ObjectTransform transform{};
    float color_tint[4] = {1, 1, 1, 1};
    float uv_scale_offset[4] = {1, 1, 0, 0};
    bool use_clamp_sampler = false;
    bool use_linear_filter = false;
};

class Scene
{
public:
    void set_imported_geometry(std::size_t mesh_count, const float (&bounds_min)[3],
        const float (&bounds_max)[3], float aspect_ratio);
    void update(const InputState& input);
    const std::vector<SceneObject>& objects() const { return objects_; }
    const CameraFrame& camera_frame() const { return camera_frame_; }
    bool back_face_culling_enabled() const { return is_back_face_culling_enabled_; }
    bool desaturation_enabled() const { return is_desaturation_enabled_; }

private:
    void update_camera_from_input(const InputState& input);
    CameraFrame camera_frame_{};
    std::vector<SceneObject> objects_;
    float reset_camera_position_[3] = {0.0f, 0.0f, -0.35f};
    float camera_position_[3] = {0.0f, 0.0f, -0.35f};
    float camera_yaw_radians_ = 0.0f;
    int previous_mouse_x_ = 0;
    bool is_camera_drag_active_ = false;
    bool is_back_face_culling_enabled_ = true;
    bool was_c_key_down_ = false;
    bool is_desaturation_enabled_ = false;
    bool was_desaturation_key_down_ = false;
};
}
