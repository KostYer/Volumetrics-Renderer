#include "scene/startup_settings.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct ScratchDirectory
{
    std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("vr-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ScratchDirectory() { std::filesystem::create_directories(path / "assets/scenes"); }
    ~ScratchDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

void write_file(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream output(path, std::ios::binary);
    output << text;
    require(output.good(), "Cannot write settings fixture");
}
}

int main()
{
    try
    {
        ScratchDirectory scratch;
        const auto settings = scratch.path / "settings.ini";
        require(vr::load_startup_settings(settings).scene == 0, "Missing settings must default to scene 0");
        // Path selection only: these files deliberately contain no geometry.
        write_file(scratch.path / "assets/scenes/scene_0.glb", "fixture 0");
        write_file(scratch.path / "assets/scenes/scene_7.glb", "fixture 7");
        require(vr::resolve_startup_scene(scratch.path).filename() == "scene_0.glb", "Default scene path wrong");
        write_file(settings, "\xEF\xBB\xBF# comment\r\n\t scene = 7 ; selected scene\r\n");
        require(vr::load_startup_settings(settings).scene == 7, "Whitespace/BOM/comments not accepted");
        require(vr::resolve_startup_scene(scratch.path) == scratch.path / "assets/scenes/scene_7.glb",
            "Selection must use supplied runtime directory, independent of working directory");
        write_file(settings, "# empty settings use scene 0\n");
        require(vr::load_startup_settings(settings).scene == 0, "Empty settings default wrong");

        for (const auto* invalid : {"scene = -1", "scene = 1.5", "scene = ../7", "scene = 7abc",
                 "scene = 4294967296", "scene =", "scene 7", "scnee = 7", "scene = 0\nscene = 7"})
        {
            write_file(settings, invalid);
            bool rejected = false;
            try { (void)vr::load_startup_settings(settings); }
            catch (const std::runtime_error& error)
            {
                rejected = std::string(error.what()).find("settings.ini:") != std::string::npos;
            }
            require(rejected, "Invalid settings must report file and line");
        }
        write_file(settings, "scene = 4294967295\n");
        require(vr::load_startup_settings(settings).scene == 4294967295u, "Maximum scene number rejected");
        write_file(settings, "scene = 8\n");
        bool missing_scene = false;
        try { (void)vr::resolve_startup_scene(scratch.path); }
        catch (const std::runtime_error& error)
        {
            const std::string message = error.what();
            missing_scene = message.find("scene_8.glb") != std::string::npos &&
                message.find("settings.ini") != std::string::npos;
        }
        require(missing_scene, "Missing selected scene must name the asset and settings file");
        std::cout << "Startup settings checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
