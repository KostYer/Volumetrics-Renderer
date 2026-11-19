#pragma once

namespace vr
{
struct DirectionalLight
{
    // World-space direction from the surface toward the source.
    float direction_to_light[3] = {0.421f, 0.737f, -0.527f};
    float color[3] = {0.72f, 0.68f, 0.58f};
    float intensity = 1.0f; // Relative multiplier, not a calibrated physical unit.
};
}
