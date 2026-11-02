#include "assets/mesh_data.h"
#include "math/transforms.h"
#include "scene/scene.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

bool near(float a, float b)
{
    return std::abs(a - b) < 0.0001f;
}

void check_mesh(const vr::MeshData& mesh, std::size_t vertices, std::size_t indices)
{
    require(mesh.vertices.size() == vertices && mesh.indices.size() == indices,
        "Primitive vertex/index counts changed");
    for (std::uint16_t index : mesh.indices)
        require(index < mesh.vertices.size(), "Primitive has an invalid index");
}
}

int main()
{
    try
    {
        check_mesh(vr::make_cube_mesh(), 24, 36);
        check_mesh(vr::make_pyramid_mesh(), 16, 18);
        const auto checker = vr::make_checker_pixels(17, 9);
        require(checker.size() == 153 && checker[0] == 0xFFFFFFFFU &&
            checker[8] == 0xFF303030U && checker[16] == 0xFFFFFFFFU &&
            checker[8 * 17] == 0xFF303030U, "Checker row/column layout changed");

        const auto model = vr::make_model_matrix({{2, 3, 4}, 0});
        const auto view = vr::make_view_matrix({{2, 3, 4}, 0});
        const auto identity = vr::multiply(view, model);
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col)
                require(near(identity.m[row][col], row == col ? 1.0f : 0.0f),
                    "View no longer cancels matching object translation");

        vr::Scene scene;
        scene.update({});
        require(near(scene.objects()[0].transform.position[0], -0.55f), "Cube initial position changed");
        require(scene.objects()[1].use_linear_filter && !scene.objects()[1].use_clamp_sampler,
            "Initial pyramid sampling mode changed");
        vr::InputState input;
        input.filtering_key = input.addressing_key = input.tiling_key = input.culling_key = true;
        scene.update(input);
        require(!scene.objects()[1].use_linear_filter && scene.objects()[1].use_clamp_sampler &&
            near(scene.objects()[1].uv_scale_offset[0], 3) && !scene.back_face_culling_enabled(),
            "Toggle key press did not update scene settings");
        scene.update(input);
        require(!scene.objects()[1].use_linear_filter && !scene.back_face_culling_enabled(),
            "Holding a key toggled it repeatedly");
        scene.update({});
        scene.update(input);
        require(scene.objects()[1].use_linear_filter && !scene.objects()[1].use_clamp_sampler &&
            near(scene.objects()[1].uv_scale_offset[0], 1) && scene.back_face_culling_enabled(),
            "Second key press did not restore settings");

        vr::Scene camera_scene;
        input = {};
        input.mouse_down = input.cursor_valid = true;
        input.mouse_x = 100;
        camera_scene.update(input);
        input.mouse_x = 120;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.yaw_radians, 0.1f), "Mouse yaw changed");
        input = {};
        input.forward = true;
        camera_scene.update(input);
        require(camera_scene.camera_frame().camera.position[0] > 0 &&
            camera_scene.camera_frame().camera.position[2] > -0.35f,
            "Forward movement did not follow camera yaw");
        input = {};
        input.reset_camera = true;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.position[2], -0.35f) &&
            near(camera_scene.camera_frame().camera.yaw_radians, 0), "Camera reset changed");
        std::cout << "Scene, geometry, input and transform checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
