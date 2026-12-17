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

struct PointLight
{
    float position_world[3] = {-2.0f, 4.0f, -2.0f};
    float color[3] = {1.0f, 0.8f, 0.55f};
    // Relative strength before distance attenuation; not calibrated physical units.
    float intensity = 8.0f;
    bool enabled = false;
};

struct SpotLight
{
    float position_world[3] = {2.0f, 5.0f, -2.0f};
    // World-space beam axis: points FROM the source into the scene.
    float direction_world[3] = {0.0f, -1.0f, 0.0f};
    float color[3] = {1.0f, 0.95f, 0.8f};
    float intensity = 12.0f;
    // Half-angles measured from the beam axis; require 0 <= inner < outer < 90.
    float inner_angle_degrees = 20.0f;
    float outer_angle_degrees = 35.0f;
    float range = 40.0f; // Spotlight shadow/fog extent; older surface lessons use no range cutoff.
    bool enabled = false;
};
}
