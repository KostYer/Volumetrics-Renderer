#pragma once

#include <cstdint>
#include <filesystem>

namespace vr
{
struct StartupSettings
{
    std::uint32_t scene = 0;
};

// Missing settings use scene 0; malformed settings are reported with file/line.
StartupSettings load_startup_settings(const std::filesystem::path& path);
// The runtime directory is the executable directory, not the working directory.
std::filesystem::path resolve_startup_scene(const std::filesystem::path& runtime_directory);
}
