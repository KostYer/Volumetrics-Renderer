#include "assets/mesh_data.h"
#include "assets/gltf_import.h"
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

void check_projection_proportions(float width, float height)
{
    const vr::CameraFrame frame{{{0, 0, 0}, 0}, 1.15f, 0.25f, -0.10f};
    const auto projection = vr::make_projection_matrix(frame, width / height);
    // Project equal horizontal/vertical world-space edges at the same depth.
    // After perspective divide and viewport mapping, their pixel lengths must match.
    constexpr float depth = 3.0f;
    const float horizontal_pixels = projection.m[0][0] / depth * width * 0.5f;
    const float vertical_pixels = projection.m[1][1] / depth * height * 0.5f;
    require(near(horizontal_pixels, vertical_pixels), "Projection stretches equal world-space edges");
    require(near(projection.m[1][1], frame.projection_scale), "Resize changed vertical framing");
}

void check_mesh(const vr::MeshData& mesh, std::size_t vertices, std::size_t indices)
{
    require(mesh.vertices.size() == vertices && mesh.indices.size() == indices,
        "Primitive vertex/index counts changed");
    for (std::uint16_t index : mesh.indices)
        require(index < mesh.vertices.size(), "Primitive has an invalid index");
}
}

int main(int argc, char** argv)
{
    try
    {
        check_projection_proportions(960, 540);
        check_projection_proportions(1200, 400);
        check_projection_proportions(400, 900);
        check_projection_proportions(600, 600);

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

        require(argc > 0, "Missing executable path");
        const auto asset = std::filesystem::absolute(argv[0]).parent_path() / "assets/scenes/ObjectsSet1.glb";
        const auto imported = vr::load_glb_scene(asset);
        require(imported.meshes.size() == 4, "Authored scene should have four mesh draws");
        check_mesh(imported.meshes[0].geometry, 24, 36);
        check_mesh(imported.meshes[1].geometry, 24, 36);
        check_mesh(imported.meshes[2].geometry, 3840, 3840);
        check_mesh(imported.meshes[3].geometry, 4, 6);
        require(near(imported.bounds_min[0], -8) && near(imported.bounds_max[2], 8), "Scene bounds changed");
        for (const auto& mesh : imported.meshes)
        {
            for (const auto& v : mesh.geometry.vertices)
            {
                require(near(v.normal[0]*v.normal[0] + v.normal[1]*v.normal[1] + v.normal[2]*v.normal[2], 1),
                    "Imported normals are not normalized");
                require(v.color[0] == 1 && v.color[3] == 1, "Missing vertex color fallback");
            }
            for (std::size_t i = 0; i < mesh.geometry.indices.size(); i += 3)
            {
                const auto& a = mesh.geometry.vertices[mesh.geometry.indices[i]];
                const auto& b = mesh.geometry.vertices[mesh.geometry.indices[i+1]];
                const auto& c = mesh.geometry.vertices[mesh.geometry.indices[i+2]];
                const float u[]{b.position[0]-a.position[0], b.position[1]-a.position[1], b.position[2]-a.position[2]};
                const float v[]{c.position[0]-a.position[0], c.position[1]-a.position[1], c.position[2]-a.position[2]};
                const float dot = (u[1]*v[2]-u[2]*v[1])*a.normal[0] +
                    (u[2]*v[0]-u[0]*v[2])*a.normal[1] + (u[0]*v[1]-u[1]*v[0])*a.normal[2];
                require(dot > 0, "Converted winding disagrees with outward normals");
            }
        }
        require(imported.meshes[0].geometry.vertices[0].position[2] > 0, "glTF Z conversion failed");
        bool missing_rejected = false;
        try { (void)vr::load_glb_scene(asset.parent_path() / "does-not-exist.glb"); }
        catch (const std::runtime_error&) { missing_rejected = true; }
        require(missing_rejected, "Missing scene was silently accepted");

        vr::Scene scene;
        scene.set_imported_geometry(imported, 16.0f/9.0f);
        require(scene.objects().size() == 4 && scene.objects()[3].mesh_index == 3, "Draw mapping failed");
        // Authored blue cube, unassigned tall cube, green sphere, orange plane.
        constexpr float expected_colors[4][4] = {
            {0.02689158f, 0.06159412f, 0.80000746f, 1},
            {1, 1, 1, 1},
            {0.05757965f, 0.80009377f, 0.09058081f, 1},
            {0.80000746f, 0.31661898f, 0.16401286f, 1}};
        for (std::size_t draw = 0; draw < 4; ++draw)
            for (int channel = 0; channel < 4; ++channel)
                require(near(scene.objects()[draw].color_tint[channel], expected_colors[draw][channel]),
                    "Authored base color / white fallback did not reach the draw tint");
        const auto initial_camera = scene.camera_frame().camera;
        scene.update({});
        require(scene.objects()[0].transform.position[0] == 0, "Imported geometry should stay static");
        vr::InputState input;
        require(!scene.desaturation_enabled(), "Desaturation should start disabled");
        input.desaturation_key = input.culling_key = true;
        scene.update(input);
        require(!scene.back_face_culling_enabled() && scene.desaturation_enabled(), "Toggle press failed");
        scene.update(input);
        require(!scene.back_face_culling_enabled() && scene.desaturation_enabled(), "Held key toggled repeatedly");
        scene.update({});
        scene.update(input);
        require(scene.back_face_culling_enabled() && !scene.desaturation_enabled(), "Second key press failed");
        input = {};
        input.forward = true;
        scene.update(input);
        input = {};
        input.reset_camera = true;
        scene.update(input);
        require(near(scene.camera_frame().camera.position[2], initial_camera.position[2]), "Imported camera reset failed");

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
