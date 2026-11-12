#pragma once

namespace vr
{
// One snapshot of input; no Windows or GPU dependencies in scene logic.
struct InputState
{
    bool forward = false, backward = false, right = false, left = false;
    bool up = false, down = false, reset_camera = false;
    bool culling_key = false, tiling_key = false, addressing_key = false, filtering_key = false;
    bool desaturation_key = false;
    bool mouse_down = false, cursor_valid = false;
    int mouse_x = 0;
};
}
