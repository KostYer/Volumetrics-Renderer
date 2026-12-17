#pragma once

#include <cstdint>
#include <filesystem>
#include <array>
#include <optional>
#include "math/transforms.h"
#include "scene/light.h"

namespace vr
{
struct StartupSettings
{
    std::uint32_t scene = 0;
};

struct SceneDefaults
{
    std::optional<CameraState> camera;
    // Azimuth from +Z toward +X; elevation above the XZ plane, in degrees.
    std::optional<std::array<float, 2>> directional_light_angles;
    // Linear HDR RGB; absent keeps the renderer's existing gray background.
    std::optional<std::array<float, 3>> background_color;
    std::optional<std::array<float, 3>> ray_color; // Linear RGB multiplier for canopy shafts only.
    std::optional<float> ray_softness;
    std::optional<float> ray_width;
    std::optional<std::array<float, 2>> ray_falloff; // Full-light height, ground brightness fraction.
    std::optional<std::array<float, 4>> ray_glow; // World anchor XYZ, gain.
    // Branch spotlight experiment preset; does not enable the older surface-only light.
    std::optional<SpotLight> spotlight;
};

// Optional scene_<number>.ini beside the GLB. Missing files keep automatic framing.
SceneDefaults load_scene_defaults(const std::filesystem::path& path);

// Missing settings use scene 0; malformed settings are reported with file/line.
StartupSettings load_startup_settings(const std::filesystem::path& path);
// The runtime directory is the executable directory, not the working directory.
std::filesystem::path resolve_startup_scene(const std::filesystem::path& runtime_directory);
}
