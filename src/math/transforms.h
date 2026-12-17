#pragma once

namespace vr
{
struct ObjectTransform
{
    float position[3];
    float rotation_y_radians;
};

struct CameraState
{
    float position[3];
    float yaw_radians;
    float pitch_radians = 0.0f; // Positive looks upward.
};

struct CameraFrame
{
    CameraState camera;
    float projection_scale; // Vertical projection scale; horizontal scale also uses viewport aspect.
    float near_plane;
    float far_plane;
};

struct Mat4
{
    float m[4][4];
};

// Row storage with column-vector transforms.
Mat4 multiply(Mat4 a, Mat4 b);
Mat4 make_model_matrix(const ObjectTransform& object);
// Full vertical field of view in degrees; must be finite and between 0 and 180.
float projection_scale_from_vertical_fov(float vertical_fov_degrees);
// aspect_ratio is the positive viewport width / height.
Mat4 make_projection_matrix(const CameraFrame& frame, float aspect_ratio);
Mat4 make_view_matrix(const CameraState& camera);
Mat4 make_spot_shadow_matrix(const float (&position)[3], const float (&direction)[3],
    float outer_half_angle_degrees, float range);
// Orthographic light view covering static world bounds, independent of the camera.
Mat4 make_directional_shadow_matrix(const float (&bounds_min)[3],
    const float (&bounds_max)[3], const float (&direction_to_light)[3]);
}
