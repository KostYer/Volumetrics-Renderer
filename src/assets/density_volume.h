#pragma once

#include <cstdint>
#include <vector>

namespace vr
{
inline constexpr std::uint32_t density_texture_size = 32;
inline constexpr std::uint32_t density_noise_seed = 1337;
inline constexpr float density_noise_frequency = 4.0f;

// Scalar density multipliers in [0,1], x fastest, then y, then z.
// Periodic on all three axes; frequency is an integer number of lattice cells [1,8].
// One or two octaves; the second doubles frequency with half the weight.
// The weighted average preserves [0,1]. All settings select a reproducible field.
std::vector<float> generate_density_volume(std::uint32_t seed = density_noise_seed,
    float cells_across_volume = density_noise_frequency, std::uint32_t octave_count = 1);
}
