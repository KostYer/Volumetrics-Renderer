#include "cmake_demo.h"

#include <iostream>

namespace
{
struct CMakeTargetSummary
{
    const char* target_name;
    const char* target_kind;
    const char* language_standard;
};

void print_target_summary(const CMakeTargetSummary& summary)
{
    std::cout << "target name: " << summary.target_name << '\n';
    std::cout << "target kind: " << summary.target_kind << '\n';
    std::cout << "language standard: " << summary.language_standard << '\n';
}
}

void run_cmake_demo()
{
    std::cout << "\nCMake basics demo\n";
    std::cout << "\n10.1/10.1 CMake target basics for this project\n";

    CMakeTargetSummary summary{"rendering_sandbox", "executable", "C++20"};
    print_target_summary(summary);

    std::cout << "CMake commands live in CMakeLists.txt, not in C++ source files\n";
    std::cout << "a CMake target is a named build thing, such as an executable or library\n";
    std::cout << "add_executable creates the rendering_sandbox target and lists its .cpp files\n";
    std::cout << "target_compile_features attaches the C++ language level to that target\n";
    std::cout << "target_compile_options attaches warning and compiler flags to that target\n";
}
