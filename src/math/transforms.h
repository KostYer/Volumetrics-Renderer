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
};

struct CameraFrame
{
    CameraState camera;
    float projection_scale; // Vertical projection scale; horizontal scale also uses viewport aspect.
    float depth_bias;
    float depth_scale;
};

struct Mat4
{
    float m[4][4];
};

// Row storage with column-vector transforms.
Mat4 multiply(Mat4 a, Mat4 b);
Mat4 make_model_matrix(const ObjectTransform& object);
// aspect_ratio is the positive viewport width / height.
Mat4 make_projection_matrix(const CameraFrame& frame, float aspect_ratio);
Mat4 make_view_matrix(const CameraState& camera);
}
