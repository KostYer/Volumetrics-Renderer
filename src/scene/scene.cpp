#include "scene/scene.h"
#include "assets/gltf_import.h"
#include "scene/startup_settings.h"

#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <numbers>
#include <random>

namespace vr
{
void Scene::set_imported_geometry(const ImportedScene& imported, float aspect_ratio)
{
    const auto mesh_count = imported.meshes.size();
    const auto& bounds_min = imported.bounds_min;
    const auto& bounds_max = imported.bounds_max;
    if (mesh_count == 0 || !std::isfinite(aspect_ratio) || aspect_ratio <= 0)
        throw std::invalid_argument("Cannot frame an empty scene or invalid aspect ratio.");
    for (int axis = 0; axis < 3; ++axis)
        if (!std::isfinite(bounds_min[axis]) || !std::isfinite(bounds_max[axis]) || bounds_min[axis] > bounds_max[axis])
            throw std::invalid_argument("Invalid imported scene bounds.");
    for (const auto& mesh : imported.meshes)
        if (mesh.material_index >= imported.materials.size())
            throw std::invalid_argument("Imported mesh has an invalid material index.");
    materials_ = imported.materials;
    orbit_blocks_.clear();
    orbit_seconds_ = 0.0;
    shot_seconds_ = -1.0;
    was_orbit_shot_key_down_ = false;
    objects_.clear();
    for (std::size_t index = 0; index < mesh_count; ++index)
    {
        const auto& mesh = imported.meshes[index];
        SceneObject object{};
        object.mesh_index = index;
        object.material_index = mesh.material_index;
        if (mesh.placements.empty()) objects_.push_back(object);
        for (const auto& placement : mesh.placements)
        {
            object.placement = placement;
            objects_.push_back(object);
        }
    }

    // A useful initial view of this static scene; preserve authored geometry scale.
    const float half_width = (bounds_max[0] - bounds_min[0]) * 0.5f;
    const float height = bounds_max[1] - bounds_min[1];
    reset_camera_position_[0] = (bounds_min[0] + bounds_max[0]) * 0.5f;
    reset_camera_position_[1] = bounds_min[1] + (std::max)(height * 0.8f, 1.0f);
    const float vertical_extent = (std::max)(reset_camera_position_[1] - bounds_min[1],
        bounds_max[1] - reset_camera_position_[1]);

    // Use a fixed reference lens for startup/reset placement. Changing the
    // rendering FOV must not move the camera to compensate for the new lens.
    constexpr float framing_fov_degrees = 60.0f;
    const float framing_scale = projection_scale_from_vertical_fov(framing_fov_degrees);
    const float distance = 1.25f * (std::max)(half_width * framing_scale / aspect_ratio, vertical_extent * framing_scale);
    reset_camera_position_[2] = bounds_min[2] - (std::max)(distance, 1.0f);
    InputState reset{};
    reset.reset_camera = true;
    update(reset);
}

void Scene::apply_defaults(const SceneDefaults& defaults)
{
    if (defaults.camera)
    {
        std::copy(std::begin(defaults.camera->position), std::end(defaults.camera->position),
            std::begin(reset_camera_position_));
        reset_camera_yaw_radians_ = defaults.camera->yaw_radians;
        reset_camera_pitch_radians_ = defaults.camera->pitch_radians;
    }
    default_directional_light_ = DirectionalLight{};
    reset_far_plane_ = defaults.far_plane.value_or(100.0f);
    if (defaults.directional_light_intensity)
        default_directional_light_.intensity = *defaults.directional_light_intensity;
    if (defaults.directional_light_angles)
    {
        constexpr float radians_per_degree = std::numbers::pi_v<float> / 180.0f;
        const float azimuth = (*defaults.directional_light_angles)[0] * radians_per_degree;
        const float elevation = (*defaults.directional_light_angles)[1] * radians_per_degree;
        auto& direction = default_directional_light_.direction_to_light;
        direction[0] = std::cos(elevation) * std::sin(azimuth);
        direction[1] = std::sin(elevation);
        direction[2] = std::cos(elevation) * std::cos(azimuth);
    }
    InputState reset{};
    reset.reset_camera = reset.reset_light = true;
    update(reset);
}

void Scene::configure_orbit(const ImportedScene& imported)
{
    // Match the authored light independently of the decorative sphere material.
    point_light_ = PointLight{{0, 0, 0}, {1.0f, 0.89f, 0.76f}, 400.0f, true};
    default_directional_light_.intensity = directional_light_.intensity = 0.0f;
    orbit_blocks_.clear();
    orbit_seconds_ = 0;
    std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> height(-1, 1);
    std::uniform_real_distribution<float> azimuth(0, 2 * std::numbers::pi_v<float>);
    std::uniform_real_distribution<double> degrees_per_second(12, 48);
    const auto block_material = materials_.size();
    materials_.push_back(Material{"Orbit blocks", {0, 0, 0, 1}});
    materials_.back().point_specular_limit = 1.0f;
    for (auto& object : objects_)
    {
        const auto& mesh = imported.meshes.at(object.mesh_index);
        if (!mesh.name.starts_with("Block ") || mesh.geometry.vertices.empty()) continue;
        orbit_blocks_.push_back(object.mesh_index);
        object.material_index = block_material;
        auto& transform = object.transform;
        transform = {};
        // Import bakes placement into the vertices. Recover each block's center.
        for (int axis = 0; axis < 3; ++axis)
        {
            const auto bounds = std::ranges::minmax_element(mesh.geometry.vertices, {},
                [axis](const Vertex& vertex) { return vertex.position[axis]; });
            transform.pivot[axis] = (bounds.min->position[axis] + bounds.max->position[axis]) * 0.5f;
        }
        // Uniform direction on the sphere, sampled only once per block.
        const float y = height(rng);
        const float radius = std::sqrt(1 - y*y);
        const float angle = azimuth(rng);
        transform.rotation_axis[0] = radius * std::cos(angle);
        transform.rotation_axis[1] = y;
        transform.rotation_axis[2] = radius * std::sin(angle);
        object.spin_radians_per_second = degrees_per_second(rng) * std::numbers::pi / 180.0;
    }
}

void Scene::update(const InputState& input)
{
    if (!orbit_blocks_.empty() && std::isfinite(input.delta_seconds) && input.delta_seconds > 0)
    {
        constexpr double turn = 2.0 * std::numbers::pi;
        orbit_seconds_ += input.delta_seconds;
        constexpr float tilt = orbit_tilt_degrees * std::numbers::pi_v<float> / 180.0f;
        const float phase = static_cast<float>(std::fmod(orbit_seconds_, 60.0) * turn / 60.0);
        const Mat4 orbit = make_model_matrix({{}, phase, {-std::sin(tilt), std::cos(tilt), 0}});
        for (const auto index : orbit_blocks_)
        {
            auto& object = objects_[index];
            auto& transform = object.transform;
            transform.rotation_radians = static_cast<float>(std::fmod(orbit_seconds_ * object.spin_radians_per_second, turn));
            // Only the center follows the ring; the spin axis stays fixed in world space.
            for (int row = 0; row < 3; ++row)
            {
                transform.position[row] = -transform.pivot[row];
                for (int col = 0; col < 3; ++col)
                    transform.position[row] += orbit.m[row][col] * transform.pivot[col];
            }
        }
    }
    exposure_stops_ = input.edits.exposure.value_or(exposure_stops_);
    if (input.edits.far_plane)
        far_plane_ = std::clamp(*input.edits.far_plane, 1.0f, 10000.0f);
    if (input.reset_camera) far_plane_ = reset_far_plane_;
    update_camera_from_input(input);
    if (input.canopy_view)
    {
        camera_position_[0] = -2.0f;
        camera_position_[1] = 1.4f;
        camera_position_[2] = 3.5f;
        camera_yaw_radians_ = std::numbers::pi_v<float>;
        camera_pitch_radians_ = 28.0f * (std::numbers::pi_v<float> / 180.0f);
        is_camera_drag_active_ = false;
    }
    if (!orbit_blocks_.empty()) update_orbit_shot(input);
    update_light_from_input(input);

    const float exposure_direction = static_cast<float>(input.exposure_up)
        - static_cast<float>(input.exposure_down);
    // One stop per second; reset takes precedence over adjustment.
    exposure_stops_ = input.reset_exposure ? 0.0f
        : std::clamp(exposure_stops_ + exposure_direction * input.delta_seconds, -8.0f, 8.0f);

    if (input.desaturation_key && !was_desaturation_key_down_)
    {
        is_desaturation_enabled_ = !is_desaturation_enabled_;
    }
    was_desaturation_key_down_ = input.desaturation_key;

    if (input.tone_mapping_key && !was_tone_mapping_key_down_)
        is_tone_mapping_enabled_ = !is_tone_mapping_enabled_;
    was_tone_mapping_key_down_ = input.tone_mapping_key;

    if (input.display_encoding_key && !was_display_encoding_key_down_)
        is_display_encoding_enabled_ = !is_display_encoding_enabled_;
    was_display_encoding_key_down_ = input.display_encoding_key;

    const float projection_scale = projection_scale_from_vertical_fov(vertical_fov_degrees_);

    camera_frame_ = CameraFrame{
        CameraState{{camera_position_[0], camera_position_[1], camera_position_[2]},
            camera_yaw_radians_, camera_pitch_radians_},
        projection_scale, near_plane_, far_plane_};

}

void Scene::update_light_from_input(const InputState& input)
{
    ambient_light_intensity_ = input.edits.ambient.value_or(ambient_light_intensity_);
    directional_light_.intensity = input.edits.intensity.value_or(directional_light_.intensity);
    const float ambient_input = static_cast<float>(input.ambient_brighter) - static_cast<float>(input.ambient_dimmer);
    ambient_light_intensity_ = input.reset_ambient ? 1.0f
        : std::clamp(ambient_light_intensity_ + ambient_input * input.delta_seconds, 0.0f, 4.0f);

    if (input.point_light_key && !was_point_light_key_down_)
        point_light_.enabled = !point_light_.enabled;
    was_point_light_key_down_ = input.point_light_key;

    if (input.spot_light_key && !was_spot_light_key_down_)
        spot_light_.enabled = !spot_light_.enabled;
    was_spot_light_key_down_ = input.spot_light_key;

    if (input.reset_light)
    {
        directional_light_ = default_directional_light_;
        return;
    }
    const float yaw_input = static_cast<float>(input.light_right) - static_cast<float>(input.light_left);
    const float elevation_input = static_cast<float>(input.light_up) - static_cast<float>(input.light_down);
    constexpr float radians_per_degree = std::numbers::pi_v<float> / 180.0f;
    const float angle_step = 60.0f * radians_per_degree * input.delta_seconds;
    if (input.edits.azimuth || input.edits.elevation || (angle_step > 0 && (yaw_input != 0 || elevation_input != 0)))
    {
        auto& direction = directional_light_.direction_to_light;
        const float yaw = input.edits.azimuth ? *input.edits.azimuth * radians_per_degree
            : std::atan2(direction[0], direction[2]) + yaw_input * angle_step;
        const float horizontal = std::sqrt(direction[0]*direction[0] + direction[2]*direction[2]);
        const float requested = input.edits.elevation ? *input.edits.elevation * radians_per_degree
            : std::atan2(direction[1], horizontal) + elevation_input * angle_step;
        const float elevation = std::clamp(requested,
            -89.0f * radians_per_degree, 89.0f * radians_per_degree);
        direction[0] = std::cos(elevation) * std::sin(yaw);
        direction[1] = std::sin(elevation);
        direction[2] = std::cos(elevation) * std::cos(yaw);
    }
    const float intensity_input = static_cast<float>(input.light_brighter) - static_cast<float>(input.light_dimmer);
    directional_light_.intensity = std::clamp(directional_light_.intensity + intensity_input * input.delta_seconds,
        0.0f, 4.0f);
}

void Scene::update_orbit_shot(const InputState& input)
{
    constexpr double duration = 12.0;
    const bool restart = input.start_orbit_shot || (input.orbit_shot_key && !was_orbit_shot_key_down_);
    was_orbit_shot_key_down_ = input.orbit_shot_key;
    if (input.reset_camera || input.forward || input.backward || input.left || input.right ||
        input.up || input.down || input.mouse_down || input.camera_scroll_steps != 0)
    {
        shot_seconds_ = -1.0;
        return;
    }
    if (restart) shot_seconds_ = 0.0;
    else if (shot_seconds_ < 0.0) return;
    else if (std::isfinite(input.delta_seconds) && input.delta_seconds > 0)
        shot_seconds_ += input.delta_seconds;

    const float t = static_cast<float>((std::min)(shot_seconds_ / duration, 1.0));
    const float ease = t * t * (3.0f - 2.0f * t);
    constexpr float degree = std::numbers::pi_v<float> / 180.0f;
    const float distance = std::lerp(8.15f, 5.5f, ease);
    const float elevation = 9.0f * degree * ease;
    const auto& light = point_light_.position_world;
    camera_position_[0] = light[0];
    camera_position_[1] = light[1] + distance * std::sin(elevation);
    camera_position_[2] = light[2] + distance * std::cos(elevation);
    // Track the light with a composition offset: right of center, rising in frame.
    camera_yaw_radians_ = std::lerp(168.0f, 169.0f, ease) * degree;
    camera_pitch_radians_ = -elevation + std::lerp(3.0f, -5.0f, ease) * degree;
    if (t >= 1.0f) shot_seconds_ = -1.0;
}

void Scene::update_camera_from_input(const InputState& input)
{
    const float speed_multiplier = input.fast_move ? 3.0f : 1.0f;
    const float move_step = camera_move_speed_ * speed_multiplier * input.delta_seconds;
    constexpr float mouse_rotation_step = 0.005f;
    constexpr float pitch_limit = 89.0f * std::numbers::pi_v<float> / 180.0f;

    if (input.mouse_down)
    {
        if (input.cursor_valid)
        {
            if (is_camera_drag_active_)
            {
                const int mouse_delta_x = input.mouse_x - previous_mouse_x_;
                const int mouse_delta_y = input.mouse_y - previous_mouse_y_;
                camera_yaw_radians_ += static_cast<float>(mouse_delta_x) * mouse_rotation_step;
                // Screen Y grows downward; dragging upward looks up.
                camera_pitch_radians_ = std::clamp(
                    camera_pitch_radians_ - static_cast<float>(mouse_delta_y) * mouse_rotation_step,
                    -pitch_limit, pitch_limit);
            }

            previous_mouse_x_ = input.mouse_x;
            previous_mouse_y_ = input.mouse_y;
            is_camera_drag_active_ = true;
        }
    }
    else
    {
        is_camera_drag_active_ = false;
    }

    if (input.reset_camera)
    {
        camera_position_[0] = reset_camera_position_[0];
        camera_position_[1] = reset_camera_position_[1];
        camera_position_[2] = reset_camera_position_[2];
        camera_yaw_radians_ = reset_camera_yaw_radians_;
        camera_pitch_radians_ = reset_camera_pitch_radians_;
        is_camera_drag_active_ = false;
    }

    const bool is_c_key_down = input.culling_key;
    if (is_c_key_down && !was_c_key_down_)
    {
        is_back_face_culling_enabled_ = !is_back_face_culling_enabled_;
    }
    was_c_key_down_ = is_c_key_down;

    const float s = std::sin(camera_yaw_radians_);
    const float c = std::cos(camera_yaw_radians_);
    float forward = 0.0f;
    float right = 0.0f;
    float up = 0.0f;

    if (input.forward)
    {
        forward += 1.0f;
    }
    if (input.backward)
    {
        forward -= 1.0f;
    }
    if (input.right)
    {
        right += 1.0f;
    }
    if (input.left)
    {
        right -= 1.0f;
    }
    if (input.up)
    {
        up += 1.0f;
    }
    if (input.down)
    {
        up -= 1.0f;
    }

    // Fly along the viewing direction; explicit ascent/descent stays world vertical.
    const float pitch_sin = std::sin(camera_pitch_radians_);
    const float pitch_cos = std::cos(camera_pitch_radians_);
    float move_x = forward * pitch_cos * s + right * c;
    float move_y = forward * pitch_sin + up;
    float move_z = forward * pitch_cos * c - right * s;

    // Combining keys must not make diagonal travel faster than single-axis travel.
    const float move_length = std::sqrt(move_x * move_x + move_y * move_y + move_z * move_z);
    if (move_length > 1.0f)
    {
        move_x /= move_length;
        move_y /= move_length;
        move_z /= move_length;
    }
    camera_position_[0] += move_x * move_step;
    camera_position_[1] += move_y * move_step;
    camera_position_[2] += move_z * move_step;

    // Wheel input is a distance per detent, independent of frame duration.
    constexpr float scroll_distance = 1.5f;
    const float scroll_step = input.camera_scroll_steps * scroll_distance * speed_multiplier;
    camera_position_[0] += pitch_cos * s * scroll_step;
    camera_position_[1] += pitch_sin * scroll_step;
    camera_position_[2] += pitch_cos * c * scroll_step;
}
}
