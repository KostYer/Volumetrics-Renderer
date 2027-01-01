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
    constants.far_plane = frame.far_plane;
    return constants;
}

void Renderer::update_draw_constants()
{
    write_frame_constants(scene_.camera_frame());
    for (std::size_t index = 0; index < scene_.objects().size(); ++index)
    {
        const SceneObject& object = scene_.objects()[index];
        const Material& material = scene_.materials().at(object.material_index);
        write_draw_constants(static_cast<UINT>(index), object, material);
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
    std::memcpy(constants.fog_direct_light, light.color, sizeof(light.color));
    constants.fog_direct_light[3] = light.intensity * fog_light_multiplier_;
    if (additive_shafts_)
    {
        constexpr float warm_tint[] = {1.65f, 0.78f, 0.32f};
        for (int channel = 0; channel < 3; ++channel)
        {
            const float tint = std::lerp(1.0f, warm_tint[channel], shaft_warmth_);
            constants.fog_direct_light[channel] *= tint;
        }
        constants.fog_direct_light[3] *= shaft_gain_;
    }
    constants.additive_shafts_enabled = additive_shafts_ ? 1u : 0u;
    constants.adaptive_shafts_enabled = adaptive_shafts_ ? 1u : 0u;
    constants.shaft_softness = shaft_softness_;
    constants.fine_fog_shadows = fine_fog_shadows_ ? 1u : 0u;
    constants.shadow_suppression = shadow_suppression_ ? 1u : 0u;
    constants.orbit_shadow_near_plane = orbit_shadow_near_plane;
    constants.orbit_tilt_degrees = Scene::orbit_tilt_degrees;
    if (orbit_depth_)
    {
        constants.orbit_shadows = orbit_shadows_ ? 1u : 0u;
    }
    std::memcpy(constants.camera_position_world, frame.camera.position, sizeof(frame.camera.position));
    constants.camera_position_world[3] = 1.0f;
    const PointLight& point = scene_.point_light();
    std::memcpy(constants.point_position_world, point.position_world, sizeof(point.position_world));
    constants.point_position_world[3] = 1.0f;
    std::memcpy(constants.point_light, point.color, sizeof(point.color));
    constants.point_light[3] = point.enabled ? point.intensity : 0.0f;
    const SpotLight& spot = scene_.spot_light();
    std::memcpy(constants.spot_position_world, spot.position_world, sizeof(spot.position_world));
    constants.spot_position_world[3] = 1.0f;
    std::memcpy(constants.spot_direction_world, spot.direction_world, sizeof(spot.direction_world));
    std::memcpy(constants.spot_light, spot.color, sizeof(spot.color));
    constants.spot_light[3] = spot.enabled ? spot.intensity : 0.0f;
    constexpr float radians_per_degree = std::numbers::pi_v<float> / 180.0f;
    constants.spot_cone[0] = std::cos(spot.inner_angle_degrees * radians_per_degree);
    constants.spot_cone[1] = std::cos(spot.outer_angle_degrees * radians_per_degree);
    const Mat4 light_matrix = make_directional_shadow_matrix(
        scene_bounds_min_, scene_bounds_max_, light.direction_to_light);
    std::memcpy(constants.light_view_projection, light_matrix.m, sizeof(constants.light_view_projection));
    return constants;
}

DrawConstants Renderer::make_draw_constants(const SceneObject& object, const Material& material) const
{
    const Mat4 model = object.model_matrix();

    DrawConstants constants{};
    std::memcpy(constants.model, model.m, sizeof(constants.model));
    std::memcpy(constants.color_tint, material.base_color, sizeof(constants.color_tint));
    constants.material_params[0] = material.alpha_cutoff;
    constants.material_params[1] = material.double_sided ? 1.0f : 0.0f;
    constants.material_params[2] = material.roughness_factor;
    constants.material_params[3] = material.normal_image < 0 ? 0 : material.normal_scale;
    constants.leaf_params[0] = material.autumn_leaves ? 1.0f : 0.0f;
    constants.leaf_params[1] = 2.0f;
    constants.foliage_phase = canopy_available_ && material.autumn_leaves
        ? static_cast<float>(foliage_phase_) : -1.0f;
    std::memcpy(constants.emission, material.emission, sizeof(material.emission));
    constants.specular_strength = material.specular_strength;
    constants.point_specular_limit = material.point_specular_limit;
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
}

void Renderer::write_draw_constants(
    UINT draw_index,
    const SceneObject& object,
    const Material& material)
{
    const DrawConstants constants = make_draw_constants(object, material);
       
    std::memcpy(
        current_frame_resources().draw_constants + (static_cast<std::size_t>(draw_index) * draw_constant_stride),
        &constants,
        sizeof(constants));
}
}
