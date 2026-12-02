#include <windows.h>

#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct Child
{
    PROCESS_INFORMATION process{};
    explicit Child(const std::filesystem::path& executable)
    {
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_SHOWNOACTIVATE;
        auto command = L"\"" + executable.wstring() + L"\"";
        require(CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
            0, nullptr, executable.parent_path().c_str(), &startup, &process) != FALSE,
            "Cannot launch startup test child.");
    }
    ~Child()
    {
        // Clean up only the process this test created, including on a failed check.
        if (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT)
        {
            TerminateProcess(process.hProcess, 2);
            WaitForSingleObject(process.hProcess, 5000);
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
};

struct WindowSearch { DWORD process_id; HWND window = nullptr; };
HWND find_window(DWORD process_id)
{
    WindowSearch search{process_id};
    EnumWindows([](HWND window, LPARAM parameter) -> BOOL {
        auto& result = *reinterpret_cast<WindowSearch*>(parameter);
        DWORD owner = 0;
        GetWindowThreadProcessId(window, &owner);
        char class_name[64]{};
        GetClassNameA(window, class_name, sizeof(class_name));
        if (owner == result.process_id && std::string(class_name) == "VolumetricsRendererWindow")
        {
            result.window = window;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&search));
    return search.window;
}

std::string title(HWND window)
{
    char text[256]{};
    GetWindowTextA(window, text, sizeof(text));
    return text;
}

void check_responsive(HWND window)
{
    DWORD_PTR response = 0;
    require(SendMessageTimeoutA(window, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK,
        1000, &response) != 0, "Loading window stopped processing messages.");
}

HWND await_loading_window(const Child& child)
{
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < limit)
    {
        require(WaitForSingleObject(child.process.hProcess, 0) == WAIT_TIMEOUT,
            "Child exited before its loading window appeared.");
        HWND window = find_window(child.process.dwProcessId);
        if (window && IsWindowVisible(window) && title(window).find("Loading scene") != std::string::npos)
        {
            check_responsive(window);
            return window;
        }
        Sleep(20);
    }
    throw std::runtime_error("No visible loading window within ten seconds.");
}

void check_successful_startup(const std::filesystem::path& executable)
{
    Child child(executable);
    HWND window = await_loading_window(child);
    require(SetWindowPos(window, nullptr, 0, 0, 816, 489,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) != FALSE, "Resize during loading failed.");
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(50);
    unsigned loading_responses = 0;
    bool ready = false;
    while (std::chrono::steady_clock::now() < limit)
    {
        require(WaitForSingleObject(child.process.hProcess, 0) == WAIT_TIMEOUT, "Child exited during startup.");
        check_responsive(window);
        if (title(window) == "Volumetrics Renderer") { ready = true; break; }
        ++loading_responses;
        Sleep(50);
    }
    require(ready && loading_responses > 0, "Startup did not transition from loading to rendering.");
    // The first frame and deferred resize must also complete without a modal/error.
    Sleep(250);
    check_responsive(window);
    PostMessageA(window, WM_CLOSE, 0, 0);
    require(WaitForSingleObject(child.process.hProcess, 10000) == WAIT_OBJECT_0, "Ready child did not close.");
    DWORD exit_code = 0;
    GetExitCodeProcess(child.process.hProcess, &exit_code);
    require(exit_code == 0, "Startup/render/resize child returned an error.");
    std::cout << "Loading window answered " << loading_responses
        << " responsiveness probes, survived resize and reached rendering.\n";
}

void check_close_during_loading(const std::filesystem::path& executable)
{
    Child child(executable);
    HWND window = await_loading_window(child);
    PostMessageA(window, WM_CLOSE, 0, 0);
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (IsWindowVisible(window) && std::chrono::steady_clock::now() < limit) Sleep(20);
    require(!IsWindowVisible(window), "Close during loading was not acknowledged promptly.");
    require(WaitForSingleObject(child.process.hProcess, 50000) == WAIT_OBJECT_0,
        "Loading child did not finish cleanup after close.");
    DWORD exit_code = 0;
    GetExitCodeProcess(child.process.hProcess, &exit_code);
    require(exit_code == 0, "Close during loading returned an error.");
    std::cout << "Close during loading hid the window promptly and cleaned up safely.\n";
}
}

int main(int argc, char** argv)
{
    try
    {
        require(argc > 0, "Missing executable path.");
        const auto executable = std::filesystem::absolute(argv[0]).parent_path() / "volumetrics_renderer.exe";
        check_successful_startup(executable);
        check_close_during_loading(executable);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
