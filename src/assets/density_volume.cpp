#include "assets/density_volume.h"

#include <cmath>
#include <stdexcept>

namespace vr
{
namespace
{
float lattice_value(std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t seed)
{
    // Integer mixing is deterministic and independent of evaluation order.
    std::uint32_t value = seed ^ (x * 0x9e3779b9u) ^ (y * 0x85ebca6bu) ^ (z * 0xc2b2ae35u);
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return static_cast<float>(value >> 8) / 16777215.0f;
}

float smooth_weight(float fraction)
{
    return fraction * fraction * (3.0f - 2.0f * fraction);
}

float blend(float first, float second, float weight)
{
    return first + (second - first) * weight;
}

float value_noise(float x, float y, float z, std::uint32_t seed, std::uint32_t period)
{
    const auto ix = static_cast<std::uint32_t>(std::floor(x));
    const auto iy = static_cast<std::uint32_t>(std::floor(y));
    const auto iz = static_cast<std::uint32_t>(std::floor(z));
    const float wx = smooth_weight(x - static_cast<float>(ix));
    const float wy = smooth_weight(y - static_cast<float>(iy));
    const float wz = smooth_weight(z - static_cast<float>(iz));
    // Reuse lattice corners across opposite faces, at each octave's period.
    // The first/last voxels are distinct samples around this continuous seam.
    const auto corner = [=](std::uint32_t cx, std::uint32_t cy, std::uint32_t cz)
    {
        return lattice_value(cx % period, cy % period, cz % period, seed);
    };
    float layers[2]{};
    for (std::uint32_t dz = 0; dz < 2; ++dz)
    {
        const float bottom = blend(corner(ix, iy, iz + dz),
            corner(ix + 1, iy, iz + dz), wx);
        const float top = blend(corner(ix, iy + 1, iz + dz),
            corner(ix + 1, iy + 1, iz + dz), wx);
        layers[dz] = blend(bottom, top, wy);
    }
    return blend(layers[0], layers[1], wz);
}
}

std::vector<float> generate_density_volume(std::uint32_t seed, float cells_across_volume,
    std::uint32_t octave_count)
{
    if (!std::isfinite(cells_across_volume) || cells_across_volume < 1.0f || cells_across_volume > 8.0f ||
        std::floor(cells_across_volume) != cells_across_volume)
        throw std::invalid_argument("Periodic density frequency must be an integer in [1,8].");
    if (octave_count < 1 || octave_count > 2)
        throw std::invalid_argument("Density octave count must be one or two.");
    constexpr auto size = density_texture_size;
    std::vector<float> density(size * size * size);
    for (std::uint32_t z = 0; z < size; ++z)
    for (std::uint32_t y = 0; y < size; ++y)
    for (std::uint32_t x = 0; x < size; ++x)
    {
        const float px = (static_cast<float>(x) + 0.5f) / size * cells_across_volume;
        const float py = (static_cast<float>(y) + 0.5f) / size * cells_across_volume;
        const float pz = (static_cast<float>(z) + 0.5f) / size * cells_across_volume;
        //octaves logic
        float weighted_density = 0.0f;
        float total_weight = 0.0f;
        float frequency_multiplier = 1.0f;
        float weight = 1.0f;
        for (std::uint32_t octave = 0; octave < octave_count; ++octave)
        {
            const auto period = static_cast<std::uint32_t>(cells_across_volume * frequency_multiplier);
            const float layer_density = value_noise(px * frequency_multiplier,
                py * frequency_multiplier, pz * frequency_multiplier, seed, period);
              
            weighted_density += layer_density * weight;
            total_weight += weight;
            frequency_multiplier *= 2.0f;
            weight *= 0.5f;
        }
        density[(z * size + y) * size + x] = weighted_density / total_weight;
    }
    return density;
}
}
