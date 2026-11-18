#pragma once

#include <string>

namespace vr
{
// CPU material parameters; the renderer packs needed values into GPU constants.
struct Material
{
    std::string name;
    float base_color[4] = {1, 1, 1, 1}; // Linear RGB and alpha.
};
}
