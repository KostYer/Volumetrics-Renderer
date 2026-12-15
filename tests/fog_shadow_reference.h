#pragma once

#include "renderer/gpu_types.h"
#include <vector>

// Independent CPU midpoint quadrature for the shipped scene1 fog/camera fixture.
// Keep geometric visibility separate from fog attenuation for diagnostic coverage.
struct FogShadowReference
{
    std::vector<double> scattering;
    std::vector<double> geometry_only;
};

// Returns sum(T_before * (1-t) * geometry_visibility * light_transmission),
// excluding light/phase/albedo, plus the previous geometry-only weights.
FogShadowReference fog_shadow_weights(
    const std::vector<float>& camera_depth, unsigned width, unsigned height,
    double camera_z, double scroll_offset, const std::vector<float>& density,
    const std::vector<float>& shadow_depth, const vr::FrameShaderConstants& frame);
