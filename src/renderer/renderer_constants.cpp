#include "renderer/renderer.h"

#include <cstring>
#include <cmath>
#include <numbers>

namespace vr
{
CameraRayConstants Renderer::make_camera_ray_constants() const
{
    const CameraFrame& frame = scene_.camera_frame();
    const Mat4 view = make_view_matrix(frame.camera);
    const float aspect = static_cast<float>(current_width_) / static_cast<float>(current_height_);
    const Mat4 projection = make_projection_matrix(frame, aspect);
    CameraRayConstants constants{};
    std::memcpy(constants.camera_world_position, frame.camera.position, sizeof(constants.camera_world_position));
    // View-matrix rows contain the camera's world-space right/up/forward axes.
    std::memcpy(constants.camera_world_right, view.m[0], sizeof(constants.camera_world_right));
    std::memcpy(constants.camera_world_up, view.m[1], sizeof(constants.camera_world_up));
    std::memcpy(constants.camera_world_forward, view.m[2], sizeof(constants.camera_world_forward));
    // Image-plane half extents at one unit of forward distance.
    constants.ray_half_width = 1.0f / projection.m[0][0];
    constants.ray_half_height = 1.0f / projection.m[1][1];
    constants.ray_preview_enabled = ray_preview_enabled_ ? 1.0f : 0.0f;
    // Use the same perspective depth mapping as the opaque scene pass.
    constants.depth_projection_a = projection.m[2][2];
    constants.depth_projection_b = projection.m[2][3];
    constants.shaft_experiment_mode = shaft_experiment_mode_;
    constants.shaft_foreground_cutoff = 10.0f;
    return constants;
}

void Renderer::update_draw_constants()
{
    write_frame_constants(scene_.camera_frame());
    for (std::size_t index = 0; index < scene_.objects().size(); ++index)
    {
        const SceneObject& object = scene_.objects()[index];
        const Material& material = scene_.materials().at(object.material_index);
        write_draw_constants(static_cast<UINT>(index), object.transform, material);
    }
}

FrameShaderConstants Renderer::make_frame_shader_constants(const CameraFrame& frame) const
{
    const Mat4 view = make_view_matrix(frame.camera);
    const float aspect_ratio = static_cast<float>(current_width_) / static_cast<float>(current_height_);
    const Mat4 projection = make_projection_matrix(frame, aspect_ratio);
    const Mat4 view_projection = multiply(projection, view);

    FrameShaderConstants constants{};
    std::memcpy(constants.view_projection, view_projection.m, sizeof(constants.view_projection));
    const DirectionalLight& light = scene_.directional_light();
    std::memcpy(constants.light_direction, light.direction_to_light, sizeof(light.direction_to_light));
    constants.light_direction[3] = 0.0f;
    const float ambient_intensity = scene_.ambient_light_intensity();
    constants.ambient_light[0] = 0.18f * ambient_intensity;
    constants.ambient_light[1] = 0.20f * ambient_intensity;
    constants.ambient_light[2] = 0.24f * ambient_intensity;
    constants.ambient_light[3] = 0.0f;
    std::memcpy(constants.direct_light, light.color, sizeof(light.color));
    constants.direct_light[3] = light.intensity;
    for (int channel = 0; channel < 3; ++channel)
    {
        const float tint = shaft_experiment_mode_ == 9 ? ray_color_[channel] : 1.0f;
        constants.fog_direct_light[channel] = light.color[channel] * tint;
    }
    constants.fog_direct_light[3] = light.intensity * fog_light_multiplier_;
    std::memcpy(constants.camera_position_world, frame.camera.position, sizeof(frame.camera.position));
    constants.camera_position_world[3] = 1.0f;
    const PointLight& point = scene_.point_light();
    std::memcpy(constants.point_position_world, point.position_world, sizeof(point.position_world));
    constants.point_position_world[3] = 1.0f;
    std::memcpy(constants.point_light, point.color, sizeof(point.color));
    constants.point_light[3] = point.enabled ? point.intensity : 0.0f;
    const bool spot_experiment = shaft_experiment_mode_ == 8;
    const SpotLight& spot = spot_experiment ? experiment_spot_ : scene_.spot_light();
    std::memcpy(constants.spot_position_world, spot.position_world, sizeof(spot.position_world));
    constants.spot_position_world[3] = 1.0f;
    std::memcpy(constants.spot_direction_world, spot.direction_world, sizeof(spot.direction_world));
    std::memcpy(constants.spot_light, spot.color, sizeof(spot.color));
    constants.spot_light[3] = spot.enabled ? spot.intensity : 0.0f;
    constexpr float radians_per_degree = std::numbers::pi_v<float> / 180.0f;
    constants.spot_cone[0] = std::cos(spot.inner_angle_degrees * radians_per_degree);
    constants.spot_cone[1] = std::cos(spot.outer_angle_degrees * radians_per_degree);
    constants.spot_cone[2] = spot.range;
    constants.spot_cone[3] = spot_experiment ? (spot_shadows_enabled_ ? 1.0f : 2.0f) : 0.0f;
    const Mat4 spot_matrix = make_spot_shadow_matrix(spot.position_world, spot.direction_world,
        spot.outer_angle_degrees, spot.range);
    std::memcpy(constants.spot_view_projection, spot_matrix.m, sizeof(constants.spot_view_projection));
    // The spotlight and canopy passes are mutually exclusive; share their XY slot.
    const bool canopy = shaft_experiment_mode_ == 9;
    constants.fog_spot_settings[0] = canopy ? ray_falloff_[0] : fog_light_multiplier_;
    constants.fog_spot_settings[1] = canopy ? ray_falloff_[1] : (spot_shadows_enabled_ ? 1.0f : 0.0f);
    constants.fog_spot_settings[2] = ray_softness_;
    constants.fog_spot_settings[3] = ray_width_;
    // Place the brightest fog on the sunward side of the authored crown.
    for (int axis = 0; axis < 3; ++axis)
        constants.canopy_glow[axis] = ray_glow_[axis] + 3.0f * light.direction_to_light[axis];
    constants.canopy_glow[3] = canopy ? ray_glow_[3] : 0.0f;
    if (spot_experiment)
    {
        constants.direct_light[3] = constants.fog_direct_light[3] = constants.point_light[3] = 0.0f;
        for (int channel = 0; channel < 3; ++channel) constants.ambient_light[channel] *= 0.04f;
    }
    const Mat4 light_matrix = make_directional_shadow_matrix(
        scene_bounds_min_, scene_bounds_max_, light.direction_to_light);
    std::memcpy(constants.light_view_projection, light_matrix.m, sizeof(constants.light_view_projection));
    return constants;
}

DrawConstants Renderer::make_draw_constants(const ObjectTransform& object, const Material& material) const
{
    const Mat4 model = make_model_matrix(object);

    DrawConstants constants{};
    std::memcpy(constants.model, model.m, sizeof(constants.model));
    std::memcpy(constants.color_tint, material.base_color, sizeof(constants.color_tint));
    constants.material_params[0] = material.alpha_cutoff;
    constants.material_params[1] = material.double_sided ? 1.0f : 0.0f;
    constants.material_params[2] = material.roughness_factor;
    constants.material_params[3] = material.normal_image < 0 ? 0 : material.normal_scale;
    constants.leaf_params[0] = material.autumn_leaves ? 1.0f : 0.0f;
    constants.leaf_params[1] = 2.0f;
    return constants;
}

void Renderer::write_frame_constants(const CameraFrame& frame)
{
    const FrameShaderConstants constants = make_frame_shader_constants(frame);
    std::memcpy(current_frame_resources().frame_constants, &constants, sizeof(constants));
    FrameShaderConstants light_constants = constants;
    // Both passes use exactly the same light projection and depth range.
    std::memcpy(light_constants.view_projection, constants.light_view_projection,
        sizeof(light_constants.view_projection));
    std::memcpy(current_frame_resources().frame_constants + frame_constant_stride,
        &light_constants, sizeof(light_constants));
    std::memcpy(light_constants.view_projection, constants.spot_view_projection,
        sizeof(light_constants.view_projection));
    std::memcpy(current_frame_resources().frame_constants + 2 * frame_constant_stride,
        &light_constants, sizeof(light_constants));
}

void Renderer::write_draw_constants(
    UINT draw_index,
    const ObjectTransform& object,
    const Material& material)
{
    const DrawConstants constants = make_draw_constants(object, material);
       
    std::memcpy(
        current_frame_resources().draw_constants + (static_cast<std::size_t>(draw_index) * draw_constant_stride),
        &constants,
        sizeof(constants));
}
}
