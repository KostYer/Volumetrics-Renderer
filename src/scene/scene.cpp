#include "scene/scene.h"

#include <cmath>

namespace vr
{
void Scene::update(const InputState& input)
{
    update_camera_from_input(input);

    if (input.desaturation_key && !was_desaturation_key_down_)
    {
        is_desaturation_enabled_ = !is_desaturation_enabled_;
    }
    was_desaturation_key_down_ = input.desaturation_key;

    constexpr float pi = 3.1415926535f;
    const float phase = static_cast<float>(frame_number_ % 960U) / 960.0f;
    const float wave = std::sin(phase * 2.0f * pi);
    const float rotation = phase * 2.0f * pi;
    camera_frame_ = CameraFrame{
        CameraState{
            {camera_position_[0], camera_position_[1], camera_position_[2]},
            camera_yaw_radians_,
        },
        1.15f,
        0.25f,
        -0.10f,
    };

    objects_[0] = SceneObject{
        PrimitiveMesh::cube,
        ObjectTransform{
            {-0.55f + (wave * 0.10f), 0.0f, 2.6f},
            rotation,
        },
        {1.0f, 0.55f + (0.20f * (1.0f - wave)), 0.25f, 1.0f},
        {1.0f, 1.0f, 0.0f, 0.0f},
        false,
        false};

    objects_[1] = SceneObject{
        PrimitiveMesh::pyramid,
        ObjectTransform{
            {0.55f - (wave * 0.10f), 0.0f, 3.1f},
            -rotation * 0.75f,
        },
        {0.20f, 0.85f, 1.0f, 1.0f},
        {is_uv_tiling_enabled_ ? 3.0f : 1.0f,
         is_uv_tiling_enabled_ ? 2.0f : 1.0f, 0.0f, 0.0f},
        is_clamp_sampler_enabled_,
        is_linear_filter_enabled_};

    ++frame_number_;
}

void Scene::update_camera_from_input(const InputState& input)
{
    constexpr float move_step = 0.035f;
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
        camera_position_[0] = 0.0f;
        camera_position_[1] = 0.0f;
        camera_position_[2] = -0.35f;
        camera_yaw_radians_ = 0.0f;
        is_camera_drag_active_ = false;
    }

    const bool is_c_key_down = input.culling_key;
    if (is_c_key_down && !was_c_key_down_)
    {
        is_back_face_culling_enabled_ = !is_back_face_culling_enabled_;
    }
    was_c_key_down_ = is_c_key_down;

    const bool is_t_key_down = input.tiling_key;
    if (is_t_key_down && !was_t_key_down_)
    {
        is_uv_tiling_enabled_ = !is_uv_tiling_enabled_;
    }
    was_t_key_down_ = is_t_key_down;

    const bool is_m_key_down = input.addressing_key;
    if (is_m_key_down && !was_m_key_down_)
    {
        is_clamp_sampler_enabled_ = !is_clamp_sampler_enabled_;
    }
    was_m_key_down_ = is_m_key_down;

    const bool is_f_key_down = input.filtering_key;
    if (is_f_key_down && !was_f_key_down_)
    {
        is_linear_filter_enabled_ = !is_linear_filter_enabled_;
    }
    was_f_key_down_ = is_f_key_down;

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
