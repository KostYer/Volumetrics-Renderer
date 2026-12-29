#include "assets/mesh_data.h"
#include "assets/gltf_import.h"
#include "math/transforms.h"
#include "scene/scene.h"

#include <array>
#include <cmath>
#include <iostream>
#include <numbers>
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

void check_exposure_controls()
{
    vr::Scene toggle_scene;
    require(toggle_scene.tone_mapping_enabled(), "Tone mapping should start enabled");
    vr::InputState toggle;
    toggle.tone_mapping_key = true;
    toggle_scene.update(toggle);
    require(!toggle_scene.tone_mapping_enabled(), "T press should disable tone mapping");
    toggle_scene.update(toggle);
    require(!toggle_scene.tone_mapping_enabled(), "Held T should not toggle repeatedly");
    toggle_scene.update({});
    toggle_scene.update(toggle);
    require(toggle_scene.tone_mapping_enabled(), "T re-press should enable tone mapping");
    require(near(toggle_scene.exposure_stops(), 0.0f), "T should not change exposure");
    require(toggle_scene.display_encoding_enabled(), "Display encoding should start enabled");
    toggle = {};
    toggle.display_encoding_key = true;
    toggle_scene.update(toggle);
    require(!toggle_scene.display_encoding_enabled(), "V press should disable display encoding");
    toggle_scene.update(toggle);
    require(!toggle_scene.display_encoding_enabled(), "Held V should not toggle repeatedly");
    toggle_scene.update({});
    toggle_scene.update(toggle);
    require(toggle_scene.display_encoding_enabled(), "V re-press should enable display encoding");
    require(toggle_scene.tone_mapping_enabled() && near(toggle_scene.exposure_stops(), 0.0f),
        "V changed tone mapping or exposure");
    const auto run = [](int frames)
    {
        vr::Scene scene;
        vr::InputState input;
        input.exposure_up = true;
        input.delta_seconds = 1.0f / frames;
        for (int i = 0; i < frames; ++i) scene.update(input);
        return scene;
    };
    auto scene = run(30);
    require(near(scene.exposure_stops(), 1.0f) && near(run(120).exposure_stops(), 1.0f),
        "Exposure adjustment depends on frame rate");
    require(near(scene.directional_light().intensity, vr::DirectionalLight{}.intensity),
        "Exposure adjustment changed lighting");
    vr::InputState input;
    input.exposure_up = input.exposure_down = true;
    input.delta_seconds = 1.0f;
    scene.update(input);
    require(near(scene.exposure_stops(), 1.0f), "Opposed exposure controls should cancel");
    input.exposure_down = false;
    for (int i = 0; i < 20; ++i) scene.update(input);
    require(near(scene.exposure_stops(), 8.0f), "Exposure upper limit failed");
    input.exposure_up = false;
    input.exposure_down = true;
    for (int i = 0; i < 20; ++i) scene.update(input);
    require(near(scene.exposure_stops(), -8.0f), "Exposure lower limit failed");
    input.reset_exposure = true;
    scene.update(input);
    require(near(scene.exposure_stops(), 0.0f), "Exposure reset must override adjustment");
}

void check_light_controls()
{
    const auto run = [](int frames, bool brighter)
    {
        vr::Scene scene;
        vr::InputState input;
        input.delta_seconds = 1.0f / frames;
        input.light_right = true;
        input.light_brighter = brighter;
        input.light_dimmer = !brighter;
        for (int i = 0; i < frames; ++i) scene.update(input);
        return scene.directional_light();
    };
    const auto slow = run(30, true);
    const auto fast = run(120, true);
    const vr::DirectionalLight initial;
    float length_squared = 0;
    for (int axis = 0; axis < 3; ++axis)
    {
        require(near(slow.direction_to_light[axis], fast.direction_to_light[axis]),
            "Light rotation depends on frame rate");
        require(near(slow.color[axis], initial.color[axis]), "Intensity control changed the light color");
        length_squared += slow.direction_to_light[axis] * slow.direction_to_light[axis];
    }
    require(near(length_squared, 1) && !near(slow.direction_to_light[0], initial.direction_to_light[0]),
        "Light direction did not rotate as a unit vector");
    require(near(slow.intensity, 2) && near(fast.intensity, 2) && near(run(60, false).intensity, 0),
        "Light intensity did not track elapsed time");
    vr::Scene scene;
    vr::InputState input;
    input.light_up = input.light_brighter = true;
    scene.update(input);
    require(near(scene.directional_light().intensity, initial.intensity) &&
        near(scene.directional_light().direction_to_light[1], initial.direction_to_light[1]),
        "Zero elapsed time changed the light");
    input.delta_seconds = 0.1f;
    for (int i = 0; i < 100; ++i) scene.update(input);
    require(near(scene.directional_light().intensity, 4) &&
        scene.directional_light().direction_to_light[1] > 0.99f, "Light upper limits failed");
    input = {};
    input.light_down = input.light_dimmer = true;
    input.delta_seconds = 0.1f;
    for (int i = 0; i < 100; ++i) scene.update(input);
    require(near(scene.directional_light().intensity, 0) &&
        scene.directional_light().direction_to_light[1] < -0.99f, "Light lower limits failed");
    input = {};
    input.reset_light = true;
    scene.update(input);
    require(near(scene.directional_light().intensity, initial.intensity), "Light intensity reset failed");
    for (int axis = 0; axis < 3; ++axis)
        require(near(scene.directional_light().direction_to_light[axis], initial.direction_to_light[axis]),
            "Light direction reset failed");
}

void check_shadow_projection()
{
    const float minimum[3] = {-5, -2, -3};
    const float maximum[3] = {7, 4, 8};
    const float directions[][3] = {{0.421f, 0.737f, -0.527f}, {0, 1, 0}, {0, -1, 0}, {1, 0, 0}};
    for (const auto& direction : directions)
    {
        const auto matrix = vr::make_directional_shadow_matrix(minimum, maximum, direction);
        for (int corner = 0; corner < 8; ++corner)
        {
            float clip[4]{};
            for (int row = 0; row < 4; ++row)
            {
                clip[row] = matrix.m[row][3];
                for (int axis = 0; axis < 3; ++axis)
                    clip[row] += matrix.m[row][axis] * ((corner & (1 << axis)) ? maximum[axis] : minimum[axis]);
                require(std::isfinite(clip[row]), "Vertical light produced a nonfinite shadow projection");
            }
            require(std::abs(clip[0]) < clip[3] && std::abs(clip[1]) < clip[3] &&
                clip[2] > 0 && clip[2] < clip[3] && near(clip[3], 1),
                "Shadow projection clipped static bounds or used perspective W");
        }
        float depth_toward_light = 0;
        for (int axis = 0; axis < 3; ++axis)
            depth_toward_light += matrix.m[2][axis] * direction[axis];
        require(depth_toward_light < 0, "Moving toward the light must reduce shadow depth");
    }
}

void check_projection_proportions(float width, float height)
{
    const vr::CameraFrame frame{{{0, 0, 0}, 0}, 1.15f, 0.1f, 100.0f};
    const auto projection = vr::make_projection_matrix(frame, width / height);
    // Project equal horizontal/vertical world-space edges at the same depth.
    // After perspective divide and viewport mapping, their pixel lengths must match.
    constexpr float depth = 3.0f;
    const float horizontal_pixels = projection.m[0][0] / depth * width * 0.5f;
    const float vertical_pixels = projection.m[1][1] / depth * height * 0.5f;
    require(near(horizontal_pixels, vertical_pixels), "Projection stretches equal world-space edges");
    require(near(projection.m[1][1], frame.projection_scale), "Resize changed vertical framing");
}

void check_projection_depth(float near_plane, float far_plane)
{
    const vr::CameraFrame frame{{{0, 0, 0}, 0}, 2.15f, near_plane, far_plane};
    const auto projection = vr::make_projection_matrix(frame, 16.0f / 9.0f);
    const auto project = [&projection](float z)
    {
        const float point[4] = {0.3f, 0.2f, z, 1.0f};
        std::array<float, 4> clip{};
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                clip[row] += projection.m[row][column] * point[column];
        return clip;
    };
    const auto near_clip = project(near_plane);
    const auto far_clip = project(far_plane);
    require(near(near_clip[2] / near_clip[3], 0.0f), "Near plane does not map to depth zero");
    require(near(far_clip[2] / far_clip[3], 1.0f), "Far plane does not map to depth one");
    const auto too_close = project(near_plane * 0.5f);
    const auto too_far = project(far_plane * 2.0f);
    require(too_close[2] < 0.0f, "Geometry before near plane is not clipped");
    require(too_far[2] > too_far[3], "Geometry beyond far plane is not clipped");
    const auto closer = project(near_plane + (far_plane - near_plane) * 0.25f);
    const auto farther = project(near_plane + (far_plane - near_plane) * 0.75f);
    const float closer_depth = closer[2] / closer[3];
    const float farther_depth = farther[2] / farther[3];
    require(0.0f < closer_depth && closer_depth < farther_depth && farther_depth < 1.0f,
        "Interior depth does not preserve near-to-far ordering");
    require(near(near_clip[3], near_plane) && near(far_clip[3], far_plane),
        "Projection no longer uses view Z for perspective division");
}

void check_mesh(const vr::MeshData& mesh, std::size_t vertices, std::size_t indices)
{
    require(mesh.vertices.size() == vertices && mesh.indices.size() == indices,
        "Primitive vertex/index counts changed");
    for (std::uint32_t index : mesh.indices)
        require(index < mesh.vertices.size(), "Primitive has an invalid index");
}

void check_fov()
{
    const float scale60 = vr::projection_scale_from_vertical_fov(60.0f);
    const float scale90 = vr::projection_scale_from_vertical_fov(90.0f);
    require(near(scale60, std::sqrt(3.0f)) && near(scale90, 1.0f),
        "Vertical FOV does not produce the expected lens scale");
    require(vr::projection_scale_from_vertical_fov(30.0f) > scale60,
        "Narrower FOV should magnify the scene");
    const auto lens60 = vr::make_projection_matrix({{{0, 0, 0}, 0}, scale60, 0.1f, 100.0f}, 16.0f/9.0f);
    const auto lens90 = vr::make_projection_matrix({{{0, 0, 0}, 0}, scale90, 0.1f, 100.0f}, 16.0f/9.0f);
    require(lens90.m[0][0] < lens60.m[0][0] && lens90.m[1][1] < lens60.m[1][1],
        "Wider FOV should reduce both screen extents at fixed depth");
}

void check_camera_timing()
{
    const auto travel = [](int frames, float delta_seconds)
    {
        vr::Scene scene;
        scene.update({});
        const auto initial = scene.camera_frame().camera;
        vr::InputState input;
        input.forward = input.right = input.up = true;
        input.delta_seconds = delta_seconds;
        for (int frame = 0; frame < frames; ++frame)
            scene.update(input);
        std::array<float, 3> displacement{};
        for (int axis = 0; axis < 3; ++axis)
            displacement[axis] = scene.camera_frame().camera.position[axis] - initial.position[axis];
        return displacement;
    };
    const auto at30 = travel(30, 1.0f / 30);
    const auto at60 = travel(60, 1.0f / 60);
    const auto at120 = travel(120, 1.0f / 120);
    const auto half_second = travel(30, 1.0f / 60);
    const auto zero_time = travel(60, 0.0f);
    for (int axis = 0; axis < 3; ++axis)
    {
        require(at60[axis] > 0, "Timed keyboard movement did not move the camera");
        require(near(at30[axis], at60[axis]) && near(at60[axis], at120[axis]),
            "Camera travel over one second depends on frame rate");
        require(near(half_second[axis] * 2, at60[axis]),
            "Camera travel is not proportional to elapsed time");
        require(near(zero_time[axis], 0), "Zero elapsed time moved the camera");
    }
}

void check_initial_framing(const vr::ImportedScene& imported, float aspect_ratio)
{
    vr::Scene scene;
    scene.set_imported_geometry(imported, aspect_ratio);
    auto frame = scene.camera_frame();
    // Startup placement uses the reference lens, independently of the user's FOV.
    frame.projection_scale = vr::projection_scale_from_vertical_fov(60.0f);
    const auto view_projection = vr::multiply(vr::make_projection_matrix(frame, aspect_ratio),
        vr::make_view_matrix(frame.camera));
    for (int corner = 0; corner < 8; ++corner)
    {
        float point[4] = {0, 0, 0, 1};
        for (int axis = 0; axis < 3; ++axis)
            point[axis] = (corner & (1 << axis)) ? imported.bounds_max[axis] : imported.bounds_min[axis];
        float clip[4]{};
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                clip[row] += view_projection.m[row][column] * point[column];
        require(clip[3] > 0 && std::abs(clip[0]) < clip[3] && std::abs(clip[1]) < clip[3],
            "Initial camera does not fit all scene bounds in the viewport");
        require(clip[2] >= 0 && clip[2] < clip[3], "Initial scene bounds are depth-clipped");
    }
}
}

static void check_orbit_spin()
{
    vr::ImportedScene imported{};
    imported.materials.resize(1);
    auto& block = imported.meshes.emplace_back();
    block.name = "Block test";
    block.geometry.vertices.resize(2);
    block.geometry.vertices[0].position[2] = 9;
    block.geometry.vertices[1].position[2] = 11;
    imported.meshes.emplace_back().name = "Sphere";
    vr::Scene scene;
    scene.set_imported_geometry(imported, 1);
    scene.configure_orbit(imported);
    const auto& color = scene.materials().at(scene.objects().at(0).material_index).base_color;
    require(color[0] == 0 && color[1] == 0 && color[2] == 0 && color[3] == 1,
        "Orbit blocks should be opaque black");
    require(scene.objects().at(1).material_index == 0 && scene.materials().at(0).base_color[0] == 1,
        "Orbit blocks should not recolor the sphere");
    vr::InputState input{};
    auto advance = [&](float seconds) {
        input.delta_seconds = seconds;
        scene.update(input);
        return vr::make_model_matrix(scene.objects().at(0).transform);
    };
    const auto first = advance(1);
    const auto second = advance(1);
    const auto twice = vr::multiply(first, first);
    const float cosine = (first.m[0][0] + first.m[1][1] + first.m[2][2] - 1) / 2;
    require(cosine > 0.66f && cosine < 0.98f, "Expected a nonzero bounded spin");
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            require(near(twice.m[i][j], second.m[i][j]), "Spin must have constant angular velocity");

    const auto quarter = advance(13);
    constexpr float tilt = vr::Scene::orbit_tilt_degrees * std::numbers::pi_v<float> / 180;
    const float expected[]{10 * std::cos(tilt), 10 * std::sin(tilt), 0};
    for (int i = 0; i < 3; ++i)
        require(near(10 * quarter.m[i][2] + quarter.m[i][3], expected[i]), "Spin displaced the orbit center");

    const auto home = scene.camera_frame().camera;
    input.orbit_shot_key = true;
    advance(0);
    const auto start = scene.camera_frame().camera;
    advance(6); // Holding Enter must not repeatedly restart the shot.
    const auto middle = scene.camera_frame().camera;
    input.orbit_shot_key = false;
    advance(6);
    const auto end = scene.camera_frame().camera;
    require(near(start.position[1], 0) && middle.position[1] > 0 && end.position[1] > middle.position[1],
        "Orbit camera should rise from the light's level");
    require(start.position[2] > middle.position[2] && middle.position[2] > end.position[2],
        "Orbit camera should push in throughout the shot");
    advance(1);
    require(near(scene.camera_frame().camera.position[2], end.position[2]), "Shot should hold its last pose");
    input.orbit_shot_key = true;
    advance(0);
    require(near(scene.camera_frame().camera.position[2], start.position[2]), "Shot should replay");
    input.orbit_shot_key = false;
    input.forward = true;
    advance(0.1f);
    input.forward = false;
    const auto manual = scene.camera_frame().camera;
    advance(1);
    require(!near(manual.position[2], start.position[2]) && near(scene.camera_frame().camera.position[2], manual.position[2]),
        "Manual movement should take over from the current pose");
    input.orbit_shot_key = true;
    advance(0);
    input.orbit_shot_key = false;
    input.reset_camera = true;
    advance(0);
    input.reset_camera = false;
    advance(1);
    require(near(scene.camera_frame().camera.position[2], home.position[2]), "Reset should cancel playback");
    input.start_orbit_shot = true;
    advance(0);
    require(near(scene.camera_frame().camera.position[2], start.position[2]), "Panel should start the same shot as Enter");
    input.start_orbit_shot = false;
    advance(6);
    require(near(scene.camera_frame().camera.position[2], middle.position[2]), "Panel shot should continue after click");
    input.start_orbit_shot = true;
    advance(0);
    require(near(scene.camera_frame().camera.position[2], start.position[2]), "Panel should restart an active shot");
}

int main(int argc, char** argv)
{
    try
    {
        check_projection_proportions(960, 540);
        check_projection_proportions(1200, 400);
        check_projection_proportions(400, 900);
        check_projection_proportions(600, 600);
        check_projection_depth(0.1f, 100.0f);
        check_projection_depth(2.0f, 20.0f);
        check_fov();
        check_camera_timing();
        check_light_controls();
        check_exposure_controls();
        check_shadow_projection();

        check_mesh(vr::make_cube_mesh(), 24, 36);
        check_mesh(vr::make_pyramid_mesh(), 16, 18);
        const auto checker = vr::make_checker_pixels(17, 9);
        require(checker.size() == 153 && checker[0] == 0xFFFFFFFFU &&
            checker[8] == 0xFF303030U && checker[16] == 0xFFFFFFFFU &&
            checker[8 * 17] == 0xFF303030U, "Checker row/column layout changed");

        check_orbit_spin();
        const auto model = vr::make_model_matrix({{2, 3, 4}, 0});
        const auto view = vr::make_view_matrix({{2, 3, 4}, 0});
        const auto identity = vr::multiply(view, model);
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col)
                require(near(identity.m[row][col], row == col ? 1.0f : 0.0f),
                    "View no longer cancels matching object translation");

        require(argc > 0, "Missing executable path");
        const auto asset = std::filesystem::absolute(argv[0]).parent_path() / "assets/scenes/scene_0.glb";
        const auto imported = vr::load_glb_scene(asset);
        check_initial_framing(imported, 16.0f/9.0f);
        check_initial_framing(imported, 4.0f/9.0f);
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
        require(near(scene.camera_frame().near_plane, 0.1f) &&
            near(scene.camera_frame().far_plane, 100.0f) &&
            std::isfinite(scene.camera_frame().projection_scale) && scene.camera_frame().projection_scale > 0,
            "Scene projection settings are invalid");
        require(scene.objects().size() == 4 && scene.objects()[3].mesh_index == 3, "Draw mapping failed");
        // Authored blue cube, unassigned tall cube, green sphere, orange plane.
        constexpr float expected_colors[4][4] = {
            {0.02689158f, 0.06159412f, 0.80000746f, 1},
            {1, 1, 1, 1},
            {0.05757965f, 0.80009377f, 0.09058081f, 1},
            {0.80000746f, 0.31661898f, 0.16401286f, 1}};
        for (std::size_t draw = 0; draw < 4; ++draw)
            for (int channel = 0; channel < 4; ++channel)
                require(near(scene.materials().at(scene.objects()[draw].material_index).base_color[channel], expected_colors[draw][channel]),
                    "Authored base color / white fallback did not reach the draw tint");
        auto invalid_material = imported;
        invalid_material.meshes[0].material_index = invalid_material.materials.size();
        bool invalid_material_rejected = false;
        try { vr::Scene invalid; invalid.set_imported_geometry(invalid_material, 16.0f/9.0f); }
        catch (const std::invalid_argument&) { invalid_material_rejected = true; }
        require(invalid_material_rejected, "Out-of-range material assignment was accepted");
        const auto initial_camera = scene.camera_frame().camera;
        scene.update({});
        require(scene.objects()[0].transform.position[0] == 0, "Imported geometry should stay static");
        vr::InputState input;
        require(!scene.desaturation_enabled(), "Desaturation should start disabled");
        require(!scene.point_light().enabled, "Point light should start disabled");
        input.point_light_key = input.desaturation_key = input.culling_key = true;
        scene.update(input);
        require(!scene.back_face_culling_enabled() && scene.desaturation_enabled(), "Toggle press failed");
        require(scene.point_light().enabled, "Point light toggle press failed");
        scene.update(input);
        require(!scene.back_face_culling_enabled() && scene.desaturation_enabled(), "Held key toggled repeatedly");
        require(scene.point_light().enabled, "Held point light key toggled repeatedly");
        scene.update({});
        scene.update(input);
        require(scene.back_face_culling_enabled() && !scene.desaturation_enabled(), "Second key press failed");
        require(!scene.point_light().enabled, "Second point light key press failed");
        require(!scene.spot_light().enabled, "Other toggles changed the spot light");
        input = {};
        input.spot_light_key = true;
        scene.update(input);
        require(scene.spot_light().enabled && !scene.point_light().enabled,
            "Spot toggle should affect only the spot light");
        scene.update(input);
        require(scene.spot_light().enabled, "Held spot key toggled repeatedly");
        input = {};
        input.reset_light = input.reset_camera = true;
        scene.update(input);
        require(scene.spot_light().enabled, "Camera/directional reset changed spot toggle");
        input = {};
        input.spot_light_key = true;
        scene.update(input);
        require(!scene.spot_light().enabled, "Second spot key press failed");
        input = {};
        input.forward = true;
        input.delta_seconds = 1.0f / 60;
        scene.update(input);
        require(scene.camera_frame().camera.position[2] > initial_camera.position[2],
            "Camera did not move before reset check");
        input = {};
        input.reset_camera = true;
        scene.update(input);
        require(near(scene.camera_frame().camera.position[2], initial_camera.position[2]), "Imported camera reset failed");

        vr::Scene camera_scene;
        input = {};
        input.mouse_down = input.cursor_valid = true;
        input.mouse_x = 100;
        input.mouse_y = 100;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.pitch_radians, 0), "Starting a drag tilted the camera");
        input.mouse_x = 120;
        input.mouse_y = 80;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.yaw_radians, 0.1f), "Mouse yaw changed");
        require(near(camera_scene.camera_frame().camera.pitch_radians, 0.1f), "Upward drag did not look up");
        constexpr float pitch_limit = 89.0f * std::numbers::pi_v<float> / 180.0f;
        input.mouse_y = -10000;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.pitch_radians, pitch_limit), "Upward pitch limit failed");
        input.mouse_y += 10;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.pitch_radians, pitch_limit - 0.05f),
            "Pitch did not immediately move away from the upper limit");
        input.mouse_y = 10000;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.pitch_radians, -pitch_limit), "Downward pitch limit failed");
        camera_scene.update({});
        input.mouse_y = 500;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.pitch_radians, -pitch_limit), "Restarting a drag jumped pitch");
        input = {};
        input.forward = true;
        input.delta_seconds = 1.0f / 60;
        camera_scene.update(input);
        require(camera_scene.camera_frame().camera.position[0] > 0 &&
            camera_scene.camera_frame().camera.position[2] > -0.35f,
            "Forward movement did not follow camera yaw");
        input = {};
        input.reset_camera = true;
        camera_scene.update(input);
        require(near(camera_scene.camera_frame().camera.position[2], -0.35f) &&
            near(camera_scene.camera_frame().camera.yaw_radians, 0) &&
            near(camera_scene.camera_frame().camera.pitch_radians, 0), "Camera reset changed");

        // Facing +X and 30 degrees upward: this world point lies two units straight ahead.
        const auto tilted_view = vr::make_view_matrix({{2, 3, 4},
            std::numbers::pi_v<float> / 2.0f, std::numbers::pi_v<float> / 6.0f});
        const float ahead[4] = {2.0f + std::sqrt(3.0f), 4, 4, 1};
        for (int row = 0; row < 4; ++row)
        {
            float coordinate = 0;
            for (int column = 0; column < 4; ++column)
                coordinate += tilted_view.m[row][column] * ahead[column];
            const float expected = row == 2 ? 2.0f : (row == 3 ? 1.0f : 0.0f);
            require(near(coordinate, expected), "Combined pitch/yaw view does not center a point ahead");
        }
        std::cout << "Scene, geometry, input and transform checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
