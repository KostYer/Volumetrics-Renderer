#include "scene/scene.h"
#include "assets/gltf_import.h"

#include <cmath>
#include <algorithm>
#include <stdexcept>

namespace vr
{
void Scene::set_imported_geometry(const ImportedScene& imported, float aspect_ratio)
{
    const auto mesh_count = imported.meshes.size();
    const auto& bounds_min = imported.bounds_min;
    const auto& bounds_max = imported.bounds_max;
    if (mesh_count == 0 || !std::isfinite(aspect_ratio) || aspect_ratio <= 0)
        throw std::invalid_argument("Cannot frame an empty scene or invalid aspect ratio.");
    for (int axis = 0; axis < 3; ++axis)
        if (!std::isfinite(bounds_min[axis]) || !std::isfinite(bounds_max[axis]) || bounds_min[axis] > bounds_max[axis])
            throw std::invalid_argument("Invalid imported scene bounds.");
    for (const auto& mesh : imported.meshes)
        if (mesh.material_index >= imported.materials.size())
            throw std::invalid_argument("Imported mesh has an invalid material index.");
    materials_ = imported.materials;
    objects_.assign(mesh_count, SceneObject{});
    for (std::size_t index = 0; index < mesh_count; ++index)
    {
        objects_[index].mesh_index = index;
        objects_[index].material_index = imported.meshes[index].material_index;
    }

    // A useful initial view of this static scene; preserve authored geometry scale.
    const float half_width = (bounds_max[0] - bounds_min[0]) * 0.5f;
    const float height = bounds_max[1] - bounds_min[1];
    reset_camera_position_[0] = (bounds_min[0] + bounds_max[0]) * 0.5f;
    reset_camera_position_[1] = bounds_min[1] + (std::max)(height * 0.8f, 1.0f);
    const float vertical_extent = (std::max)(reset_camera_position_[1] - bounds_min[1],
        bounds_max[1] - reset_camera_position_[1]);

    // Use a fixed reference lens for startup/reset placement. Changing the
    // rendering FOV must not move the camera to compensate for the new lens.
    constexpr float framing_fov_degrees = 60.0f;
    const float framing_scale = projection_scale_from_vertical_fov(framing_fov_degrees);
    const float distance = 1.25f * (std::max)(half_width * framing_scale / aspect_ratio, vertical_extent * framing_scale);
    reset_camera_position_[2] = bounds_min[2] - (std::max)(distance, 1.0f);
    InputState reset{};
    reset.reset_camera = true;
    update(reset);
}

void Scene::update(const InputState& input)
{
    update_camera_from_input(input);

    if (input.desaturation_key && !was_desaturation_key_down_)
    {
        is_desaturation_enabled_ = !is_desaturation_enabled_;
    }
    was_desaturation_key_down_ = input.desaturation_key;

    const float projection_scale = projection_scale_from_vertical_fov(vertical_fov_degrees_);

    camera_frame_ = CameraFrame{
        CameraState{{camera_position_[0], camera_position_[1], camera_position_[2]}, camera_yaw_radians_},
        projection_scale, near_plane_, far_plane_};

}

void Scene::update_camera_from_input(const InputState& input)
{
    const float move_step = camera_move_speed_ * input.delta_seconds;
    constexpr float mouse_yaw_step = 0.005f;

    if (input.mouse_down)
    {
        if (input.cursor_valid)
        {
            if (is_camera_drag_active_)
            {
                const int mouse_delta_x = input.mouse_x - previous_mouse_x_;
                camera_yaw_radians_ += static_cast<float>(mouse_delta_x) * mouse_yaw_step;
            }

            previous_mouse_x_ = input.mouse_x;
            is_camera_drag_active_ = true;
        }
    }
    else
    {
        is_camera_drag_active_ = false;
    }

    if (input.reset_camera)
    {
        camera_position_[0] = reset_camera_position_[0];
        camera_position_[1] = reset_camera_position_[1];
        camera_position_[2] = reset_camera_position_[2];
        camera_yaw_radians_ = 0.0f;
        is_camera_drag_active_ = false;
    }

    const bool is_c_key_down = input.culling_key;
    if (is_c_key_down && !was_c_key_down_)
    {
        is_back_face_culling_enabled_ = !is_back_face_culling_enabled_;
    }
    was_c_key_down_ = is_c_key_down;

    const float s = std::sin(camera_yaw_radians_);
    const float c = std::cos(camera_yaw_radians_);
    float forward = 0.0f;
    float right = 0.0f;
    float up = 0.0f;

    if (input.forward)
    {
        forward += 1.0f;
    }
    if (input.backward)
    {
        forward -= 1.0f;
    }
    if (input.right)
    {
        right += 1.0f;
    }
    if (input.left)
    {
        right -= 1.0f;
    }
    if (input.up)
    {
        up += 1.0f;
    }
    if (input.down)
    {
        up -= 1.0f;
    }

    camera_position_[0] += ((forward * s) + (right * c)) * move_step;
    camera_position_[1] += up * move_step;
    camera_position_[2] += ((forward * c) - (right * s)) * move_step;
}
}
