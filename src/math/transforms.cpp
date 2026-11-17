#include "math/transforms.h"

#include <cmath>
#include <numbers>

namespace vr
{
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
    const float s = std::sin(object.rotation_y_radians);
    const float c = std::cos(object.rotation_y_radians);
    const float tx = object.position[0];
    const float ty = object.position[1];
    const float tz = object.position[2];

    return Mat4{{
        {c, 0.0f, s, tx},
        {0.0f, 1.0f, 0.0f, ty},
        {-s, 0.0f, c, tz},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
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
    const float s = std::sin(-camera.yaw_radians);
    const float c = std::cos(-camera.yaw_radians);
    const float tx = -camera.position[0];
    const float ty = -camera.position[1];
    const float tz = -camera.position[2];

    return Mat4{{
        {c, 0.0f, s, (c * tx) + (s * tz)},
        {0.0f, 1.0f, 0.0f, ty},
        {-s, 0.0f, c, (-s * tx) + (c * tz)},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
}
}
