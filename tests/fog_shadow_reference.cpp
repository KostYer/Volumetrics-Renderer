#include "fog_shadow_reference.h"
#include "assets/density_volume.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <thread>

#ifdef _MSC_VER
#pragma runtime_checks("", off)
#pragma optimize("gt", on)
#endif

FogShadowReference fog_shadow_weights(
    const std::vector<float>& camera_depth, unsigned width, unsigned height,
    double camera_z, double scroll_offset, const std::vector<float>& density,
    const std::vector<float>& shadow_depth, const vr::FrameShaderConstants& frame)
{
    const int side = int(std::sqrt(double(shadow_depth.size())));
    if (side * side != shadow_depth.size() || camera_depth.size() != std::size_t(width) * height)
        throw std::runtime_error("Invalid CPU fog-shadow fixture dimensions.");
    // A 5x5 linearly filtered comparison kernel touches a 6x6 texel region.
    // Conservative extrema make uniform lit/blocked queries cheap without changing
    // the result. Only depth boundaries need all 25 bilinear comparison taps.
    std::vector<float> low(shadow_depth.size()), high(low.size());
    std::vector<float> row_low(low.size()), row_high(low.size());
    for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x)
    {
        float minimum = 1, maximum = 0;
        for (int dx = -2; dx <= 3; ++dx)
        {
            const float value = shadow_depth[y * side + std::clamp(x + dx, 0, side - 1)];
            minimum = std::min(minimum, value);
            maximum = std::max(maximum, value);
        }
        row_low[y * side + x] = minimum;
        row_high[y * side + x] = maximum;
    }
    for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x)
    {
        float minimum = 1, maximum = 0;
        for (int dy = -2; dy <= 3; ++dy)
        {
            const auto index = std::clamp(y + dy, 0, side - 1) * side + x;
            minimum = std::min(minimum, row_low[index]);
            maximum = std::max(maximum, row_high[index]);
        }
        low[y * side + x] = minimum;
        high[y * side + x] = maximum;
    }
    const auto visibility = [&](double wx, double wy, double wz)
    {
        double clip[4]{};
        for (int row = 0; row < 4; ++row)
            clip[row] = frame.light_view_projection[row][0] * wx +
                frame.light_view_projection[row][1] * wy +
                frame.light_view_projection[row][2] * wz + frame.light_view_projection[row][3];
        const double u = clip[0] / clip[3] * 0.5 + 0.5;
        const double v = 0.5 - clip[1] / clip[3] * 0.5;
        const double depth = clip[2] / clip[3];
        if (u < 0 || u > 1 || v < 0 || v > 1 || depth < 0 || depth > 1) return 1.0;
        const double comparison = depth - 0.0025;
        const double tx = u * side - 0.5, ty = v * side - 0.5;
        const int ix = int(std::floor(tx)), iy = int(std::floor(ty));
        // At a clamp edge the nearest in-range base covers a conservative superset.
        const auto index = std::clamp(iy, 0, side - 1) * side + std::clamp(ix, 0, side - 1);
        if (comparison <= low[index]) return 1.0;
        if (comparison > high[index]) return 0.0;
        const double fx = tx - ix, fy = ty - iy;
        const auto compare = [&](int x, int y)
        {
            const auto value = shadow_depth[std::clamp(y, 0, side - 1) * side + std::clamp(x, 0, side - 1)];
            return comparison <= value ? 1.0 : 0.0;
        };
        double sum = 0;
        for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx)
        {
            const int x = ix + dx, y = iy + dy;
            const double top = std::lerp(compare(x, y), compare(x + 1, y), fx);
            const double bottom = std::lerp(compare(x, y + 1), compare(x + 1, y + 1), fx);
            sum += std::lerp(top, bottom, fy);
        }
        return sum / 25.0;
    };
    const auto sample_density = [&](double wx, double wy, double wz)
    {
        constexpr int size = vr::density_texture_size;
        const double uvw[3] = {wx / 40.0 - scroll_offset, wy / 40.0, wz / 40.0};
        int lower[3], upper[3];
        double fraction[3];
        for (int axis = 0; axis < 3; ++axis)
        {
            const double texel = (uvw[axis] - std::floor(uvw[axis])) * size - 0.5;
            const int base = int(std::floor(texel));
            lower[axis] = (base + size) % size;
            upper[axis] = (lower[axis] + 1) % size;
            fraction[axis] = texel - base;
        }
        const auto row = [&](int y, int z)
        {
            const int offset = (z * size + y) * size;
            return std::lerp(double(density[offset + lower[0]]), double(density[offset + upper[0]]), fraction[0]);
        };
        const double front = std::lerp(row(lower[1], lower[2]), row(upper[1], lower[2]), fraction[1]);
        const double back = std::lerp(row(lower[1], upper[2]), row(upper[1], upper[2]), fraction[1]);
        return std::clamp((std::lerp(front, back, fraction[2]) - 0.4) / 0.6, 0.0, 1.0);
    };
    const double half_height = std::tan(25.0 * std::acos(-1.0) / 180.0);
    const double half_width = half_height * width / height;
    const float a = 100.0f / (100.0f - 0.1f), b = -a * 0.1f;
    const double lower[3] = {-26.382906, -2.496217, -31.696640};
    const double upper[3] = {26.382906, 14.535171, 21.069172};
    const double light_length = std::sqrt(
        double(frame.light_direction[0]) * frame.light_direction[0] +
        double(frame.light_direction[1]) * frame.light_direction[1] +
        double(frame.light_direction[2]) * frame.light_direction[2]);
    const double light_direction[3] = {frame.light_direction[0] / light_length,
        frame.light_direction[1] / light_length, frame.light_direction[2] / light_length};
    const auto light_transmission = [&](double wx, double wy, double wz)
    {
        const double position[3] = {wx, wy, wz};
        double length = 1e30;
        // P is inside the authored world box. Find the nearest forward face
        // directly in world space, independently of the shader's local slabs.
        for (int axis = 0; axis < 3; ++axis)
        {
            if (light_direction[axis] == 0) continue;
            const double face = light_direction[axis] > 0 ? upper[axis] : lower[axis];
            length = std::min(length, (face - position[axis]) / light_direction[axis]);
        }
        if (length <= 0) return 1.0;
        const double segment = length / 16;
        double optical_depth = 0;
        for (int sample = 0; sample < 16; ++sample)
        {
            // Integrate in light travel order: volume entry back toward P.
            const double distance = length - (sample + 0.5) * segment;
            optical_depth += 0.08 * segment * sample_density(
                wx + light_direction[0] * distance,
                wy + light_direction[1] * distance,
                wz + light_direction[2] * distance);
        }
        return std::exp(-optical_depth);
    };
    FogShadowReference weights{std::vector<double>(camera_depth.size()),
        std::vector<double>(camera_depth.size())};
    const unsigned workers = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    const auto integrate_rows = [&](unsigned worker)
    {
    for (unsigned y = worker; y < height; y += workers)
    for (unsigned x = 0; x < width; ++x)
    {
        const auto index = std::size_t(y) * width + x;
        const double direction[3] = {-(2.0 * (x + 0.5) / width - 1) * half_width,
            (1 - 2.0 * (y + 0.5) / height) * half_height, -1};
        const double origin[3] = {0, 6, camera_z};
        double entry = 0, exit = 1e30;
        for (int axis = 0; axis < 3; ++axis)
        {
            if (direction[axis] == 0)
            {
                if (origin[axis] < lower[axis] || origin[axis] > upper[axis]) exit = -1;
                continue;
            }
            const double first = (lower[axis] - origin[axis]) / direction[axis];
            const double second = (upper[axis] - origin[axis]) / direction[axis];
            entry = std::max(entry, std::min(first, second));
            exit = std::min(exit, std::max(first, second));
        }
        if (camera_depth[index] < 1)
            exit = std::min(exit, double(b) / (camera_depth[index] - double(a)));
        if (exit <= entry) continue;
        const double delta = (exit - entry) / 64;
        const double step_length = delta * std::sqrt(direction[0] * direction[0] + direction[1] * direction[1] + 1);
        double transmission = 1, weight = 0, geometry_weight = 0;
        for (int sample = 0; sample < 64; ++sample)
        {
            const double distance = entry + (sample + 0.5) * delta;
            const double wx = direction[0] * distance;
            const double wy = 6 + direction[1] * distance;
            const double wz = camera_z - distance;
            const double density_value = sample_density(wx, wy, wz);
            const double segment_loss = -std::expm1(-0.08 * density_value * step_length);
            if (segment_loss > 0)
            {
                const double contribution = transmission * segment_loss * visibility(wx, wy, wz);
                geometry_weight += contribution;
                if (contribution > 0)
                    weight += contribution * light_transmission(wx, wy, wz);
            }
            transmission *= 1 - segment_loss;
        }
        weights.scattering[index] = weight;
        weights.geometry_only[index] = geometry_weight;
    }
    };
    {
        // Full-image nested quadrature is test-only; independent rows share no writes.
        std::vector<std::jthread> threads;
        for (unsigned worker = 0; worker < workers; ++worker)
            threads.emplace_back(integrate_rows, worker);
    }
    return weights;
}
