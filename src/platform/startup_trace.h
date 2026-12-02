#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <windows.h>

namespace vr
{
// Opt-in startup diagnosis: set VR_STARTUP_TRACE to an output file path.
class StartupTimer
{
public:
    explicit StartupTimer(const std::string& label) : label_(label) {}
    ~StartupTimer()
    {
        try
        {
            const DWORD length = GetEnvironmentVariableW(L"VR_STARTUP_TRACE", nullptr, 0);
            if (length == 0) return;
            std::wstring path(length, L'\0');
            const DWORD copied = GetEnvironmentVariableW(L"VR_STARTUP_TRACE", path.data(), length);
            if (copied == 0 || copied >= length) return;
            path.resize(copied);
            const auto elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start_).count();
            std::ofstream(std::filesystem::path(path), std::ios::app) << label_ << ": " << elapsed << " ms\n";
        }
        catch (...) { /* Diagnostics must not affect startup. */ }
    }
private:
    std::string label_;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
};
}
