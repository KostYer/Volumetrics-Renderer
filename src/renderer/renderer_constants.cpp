#include "renderer/renderer.h"

#include <cstring>

namespace vr
{
void Renderer::update_draw_constants()
{
    write_frame_constants(scene_.camera_frame());
    for (std::size_t index = 0; index < scene_.objects().size(); ++index)
    {
        const SceneObject& object = scene_.objects()[index];
        write_draw_constants(static_cast<UINT>(index), object.transform, object.color_tint, object.uv_scale_offset,
            object.use_clamp_sampler, object.use_linear_filter);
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
    constants.light_direction[0] = 0.421f;
    constants.light_direction[1] = 0.737f;
    constants.light_direction[2] = -0.527f;
    constants.light_direction[3] = 0.0f;
    constants.ambient_light[0] = 0.18f;
    constants.ambient_light[1] = 0.20f;
    constants.ambient_light[2] = 0.24f;
    constants.ambient_light[3] = 0.0f;
    constants.direct_light[0] = 0.72f;
    constants.direct_light[1] = 0.68f;
    constants.direct_light[2] = 0.58f;
    constants.direct_light[3] = 0.0f;
    return constants;
}

DrawConstants Renderer::make_draw_constants(
    const ObjectTransform& object,
    const float (&color_tint)[4],
    const float (&uv_scale_offset)[4],
    bool use_clamp_sampler,
    bool use_linear_filter) const
{
    const Mat4 model = make_model_matrix(object);

    DrawConstants constants{};
    std::memcpy(constants.model, model.m, sizeof(constants.model));
    std::memcpy(constants.color_tint, color_tint, sizeof(constants.color_tint));
    std::memcpy(constants.uv_scale_offset, uv_scale_offset, sizeof(constants.uv_scale_offset));
    constants.use_clamp_sampler = use_clamp_sampler ? 1U : 0U;
    constants.use_linear_filter = use_linear_filter ? 1U : 0U;
    return constants;
}

void Renderer::write_frame_constants(const CameraFrame& frame)
{
    const FrameShaderConstants constants = make_frame_shader_constants(frame);
    std::memcpy(current_frame_resources().frame_constants, &constants, sizeof(constants));
}

void Renderer::write_draw_constants(
    UINT draw_index,
    const ObjectTransform& object,
    const float (&color_tint)[4],
    const float (&uv_scale_offset)[4],
    bool use_clamp_sampler,
    bool use_linear_filter)
{
    const DrawConstants constants = make_draw_constants(
        object, color_tint, uv_scale_offset, use_clamp_sampler, use_linear_filter);
    std::memcpy(
        current_frame_resources().draw_constants + (static_cast<std::size_t>(draw_index) * draw_constant_stride),
        &constants,
        sizeof(constants));
}
}
