#include "math/transforms.h"

#include <cmath>
#include <numbers>
#include <algorithm>
#include <DirectXMath.h>

namespace vr
{
Mat4 make_directional_shadow_matrix(const float (&bounds_min)[3],
    const float (&bounds_max)[3], const float (&direction_to_light)[3])
{
    using namespace DirectX;
    const XMVECTOR minimum = XMVectorSet(bounds_min[0], bounds_min[1], bounds_min[2], 0);
    const XMVECTOR maximum = XMVectorSet(bounds_max[0], bounds_max[1], bounds_max[2], 0);
    const XMVECTOR center = (minimum + maximum) * 0.5f;
    // A padded bounding sphere fits at every light rotation, including vertical views.
    const float radius = std::max(XMVectorGetX(XMVector3Length(maximum - minimum)) * 0.55f, 0.1f);
    const XMVECTOR toward_light = XMVector3Normalize(
        XMVectorSet(direction_to_light[0], direction_to_light[1], direction_to_light[2], 0));
    const XMVECTOR eye = center + toward_light * (2.0f * radius);
    const XMVECTOR up = std::abs(XMVectorGetY(toward_light)) > 0.99f
        ? XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
    const XMMATRIX view = XMMatrixLookAtLH(eye, center, up);
    // DirectXMath uses row vectors; our shader multiplies column vectors by stored rows.
    XMFLOAT4X4 rows;
    XMStoreFloat4x4(&rows, XMMatrixTranspose(view));
    Mat4 light_view{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) light_view.m[r][c] = rows.m[r][c];
    
    const float near_plane = radius;
    const float far_plane = 3.0f * radius;

    const float inverse_radius = 1.0f / radius;
    const float depth_range = far_plane - near_plane;

    Mat4 projection{{
        {inverse_radius, 0.0f, 0.0f, 0.0f},
        {0.0f, inverse_radius, 0.0f, 0.0f},
        {0.0f, 0.0f, 1.0f / depth_range, -near_plane / depth_range},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
    
    return multiply(projection, light_view);
}

Mat4 multiply(Mat4 a, Mat4 b)
{
    Mat4 result{};

    for (int row = 0; row < 4; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            for (int k = 0; k < 4; ++k)
            {
                result.m[row][column] += a.m[row][k] * b.m[k][column];
            }
        }
    }

    return result;
}

Mat4 make_model_matrix(const ObjectTransform& object)
{
    const float s = std::sin(object.rotation_radians);
    const float c = std::cos(object.rotation_radians);
    const float k = 1.0f - c;
    const auto& [x, y, z] = object.rotation_axis;
    // Rodrigues rotation around the pivot: R * (vertex - pivot) + pivot + position.
    Mat4 model{{
        {c + k*x*x, k*x*y - s*z, k*x*z + s*y, 0},
        {k*x*y + s*z, c + k*y*y, k*y*z - s*x, 0},
        {k*x*z - s*y, k*y*z + s*x, c + k*z*z, 0},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
    for (int row = 0; row < 3; ++row)
    {
        model.m[row][3] = object.position[row] + object.pivot[row];
        for (int col = 0; col < 3; ++col)
            model.m[row][3] -= model.m[row][col] * object.pivot[col];
    }
    return model;
}

float projection_scale_from_vertical_fov(float vertical_fov_degrees)
{
    const float radians = vertical_fov_degrees * (std::numbers::pi_v<float> / 180.0f);
    return 1.0f / std::tan(radians * 0.5f);
}

Mat4 make_projection_matrix(const CameraFrame& frame, float aspect_ratio)
{
    float A = frame.far_plane / (frame.far_plane - frame.near_plane);
    float B = -1.0f * A * frame.near_plane;
    
    return Mat4{{
        {frame.projection_scale / aspect_ratio, 0.0f, 0.0f, 0.0f},
        {0.0f, frame.projection_scale, 0.0f, 0.0f},
        {0.0f, 0.0f, A, B},
        {0.0f, 0.0f, 1.0f, 0.0f},
    }};
}

Mat4 make_view_matrix(const CameraState& camera)
{
    const float sy = std::sin(camera.yaw_radians);
    const float cy = std::cos(camera.yaw_radians);
    const float sp = std::sin(camera.pitch_radians);
    const float cp = std::cos(camera.pitch_radians);
    const float tx = -camera.position[0];
    const float ty = -camera.position[1];
    const float tz = -camera.position[2];

    return Mat4{{
        // Camera right, up, and forward axes; inverse camera rotation/translation.
        {cy, 0.0f, -sy, (cy * tx) - (sy * tz)},
        {-sy * sp, cp, -cy * sp, (-sy * sp * tx) + (cp * ty) - (cy * sp * tz)},
        {sy * cp, sp, cy * cp, (sy * cp * tx) + (sp * ty) + (cy * cp * tz)},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
}
}
