#include "assets/density_volume.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

int main()
{
    try
    {
        const auto first = vr::generate_density_volume();
        const auto repeat = vr::generate_density_volume();
        const auto other = vr::generate_density_volume(vr::density_noise_seed + 1);
        constexpr auto size = vr::density_texture_size;
        if (first.size() != size * size * size || first != repeat || first == other)
            throw std::runtime_error("Density size/reproducibility/seed selection failed.");
        for (float value : first)
            if (!std::isfinite(value) || value < 0 || value > 1)
                throw std::runtime_error("Density outside finite [0,1].");
        const auto [low, high] = std::minmax_element(first.begin(), first.end());
        if (*high - *low < 0.5f)
            throw std::runtime_error("Density lacks useful variation.");
        double previous_change = 0.0;
        // Independently combine complete single-scale fields. Normalization must
        // preserve amplitude rather than making a second layer increase density.
        for (float frequency : {2.0f, 4.0f})
        {
            const auto broad = vr::generate_density_volume(vr::density_noise_seed, frequency);
            const auto fine = vr::generate_density_volume(vr::density_noise_seed, frequency * 2.0f);
            const auto layered = vr::generate_density_volume(vr::density_noise_seed, frequency, 2);
            if (layered == broad || layered == fine ||
                layered != vr::generate_density_volume(vr::density_noise_seed, frequency, 2) ||
                layered == vr::generate_density_volume(vr::density_noise_seed + 1, frequency, 2))
                throw std::runtime_error("Octave scale/seed selection or reproducibility failed.");
            for (std::size_t i = 0; i < layered.size(); ++i)
                if (std::abs(layered[i] - (broad[i] + 0.5f * fine[i]) / 1.5f) > 0.000001f)
                    throw std::runtime_error("Octave density is not the normalized blend of both scales.");
        }
        for (float value : vr::generate_density_volume(vr::density_noise_seed, 8.0f, 2))
            if (!std::isfinite(value) || value < 0 || value > 1)
                throw std::runtime_error("Highest octave preset exceeds density bounds.");
        if (first != vr::generate_density_volume(vr::density_noise_seed, 4.0f, 1))
            throw std::runtime_error("Single octave changed the existing default field.");
        for (std::uint32_t invalid : {0u, 3u, std::numeric_limits<std::uint32_t>::max()})
        {
            bool rejected = false;
            try { (void)vr::generate_density_volume(vr::density_noise_seed, 4.0f, invalid); }
            catch (const std::invalid_argument&) { rejected = true; }
            if (!rejected) throw std::runtime_error("Invalid octave count accepted.");
        }
        for (float frequency : {2.0f, 4.0f, 8.0f})
        {
            const auto values = vr::generate_density_volume(vr::density_noise_seed, frequency);
            if (values != vr::generate_density_volume(vr::density_noise_seed, frequency))
                throw std::runtime_error("Frequency regeneration is not reproducible.");
            double change = 0.0;
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                if (!std::isfinite(values[i]) || values[i] < 0 || values[i] > 1)
                    throw std::runtime_error("Frequency changed density bounds.");
                if (i % size + 1 < size) change += std::abs(values[i + 1] - values[i]);
            }
            if (change <= previous_change)
                throw std::runtime_error("Higher frequency did not increase spatial variation for the fixed seed.");
            previous_change = change;
        }
        for (float invalid : {0.0f, -1.0f, 2.5f, 9.0f, std::numeric_limits<float>::infinity(),
                 std::numeric_limits<float>::quiet_NaN()})
        {
            bool rejected = false;
            try { (void)vr::generate_density_volume(vr::density_noise_seed, invalid); }
            catch (const std::invalid_argument&) { rejected = true; }
            if (!rejected) throw std::runtime_error("Invalid frequency accepted.");
        }
        // Coherent noise should change gently in all three directions; an array
        // of independent random voxels or duplicated Z slices violates this.
        for (std::size_t stride : {std::size_t(1), std::size_t(size), std::size_t(size * size)})
        {
            float largest_neighbor_change = 0;
            double total_change = 0;
            std::size_t count = 0;
            for (std::size_t i = 0; i < first.size(); ++i)
            {
                // Include opposite-face neighbors: periodic noise must be as
                // coherent across the join as inside the texture.
                const auto neighbor = (i / stride) % size == size - 1
                    ? i - (size - 1) * stride : i + stride;
                const float change = std::abs(first[neighbor] - first[i]);
                largest_neighbor_change = std::max(largest_neighbor_change, change);
                total_change += change;
                ++count;
            }
            if (largest_neighbor_change > 0.2f || total_change / count < 0.005)
                throw std::runtime_error("Density spatial continuity/axis variation failed.");
        }
        std::cout << "Density seed reproducibility, bounds and 3D continuity passed.\n";
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
