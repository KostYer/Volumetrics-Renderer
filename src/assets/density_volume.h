#pragma once

#include <cstdint>
#include <vector>

namespace vr
{
inline constexpr std::uint32_t density_texture_size = 32;
inline constexpr std::uint32_t density_noise_seed = 1337;

// Scalar density multipliers in [0,1], x fastest, then y, then z.
// Startup-only CPU generation; seed selects a reproducible spatial pattern.
std::vector<float> generate_density_volume(std::uint32_t seed = density_noise_seed);
}
