cmake_minimum_required(VERSION 3.25)

project(CppRenderingJourney
    VERSION 0.1.0
    DESCRIPTION "A modern C++ rendering-learning project"
    LANGUAGES CXX
)

option(CPPRJ_ENABLE_ASAN "Enable AddressSanitizer instrumentation" OFF)
option(CPPRJ_ENABLE_DIRECTX_SANDBOX "Build the Windows DirectX 12 sandbox target" OFF)

add_executable(rendering_sandbox
    src/main.cpp
    src/lifetime_demo.cpp
    src/pointers_demo.cpp
    src/stack_heap_demo.cpp
    src/smart_pointers_demo.cpp
    src/value_semantics_demo.cpp
    src/const_demo.cpp
    src/stl_containers_demo.cpp
    src/classes_demo.cpp
    src/headers_compilation_demo.cpp
    src/translation_unit_helpers.cpp
    src/cmake_demo.cpp
    src/lambdas_demo.cpp
    src/templates_demo.cpp
    src/performance_memory_demo.cpp
    src/concurrency_demo.cpp
    src/tooling_debugging_demo.cpp
    src/rendering_demo.cpp
)

target_compile_features(rendering_sandbox PRIVATE cxx_std_20)
set_target_properties(rendering_sandbox PROPERTIES
    CXX_EXTENSIONS OFF
)

if(MSVC)
    target_compile_options(rendering_sandbox PRIVATE
        /W4
        /permissive-
        /EHsc
        /Zc:__cplusplus
    )
else()
    target_compile_options(rendering_sandbox PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

if(WIN32 AND CPPRJ_ENABLE_DIRECTX_SANDBOX)
    add_executable(directx_sandbox WIN32
        src/directx_sandbox.cpp
    )

    target_compile_features(directx_sandbox PRIVATE cxx_std_20)
    set_target_properties(directx_sandbox PROPERTIES
        CXX_EXTENSIONS OFF
    )

    if(MSVC)
        target_compile_options(directx_sandbox PRIVATE
            /W4
            /permissive-
            /EHsc
            /Zc:__cplusplus
        )
    else()
        target_compile_options(directx_sandbox PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

    target_link_libraries(directx_sandbox PRIVATE
        d3d12
        d3dcompiler
        dxgi
    )
endif()

if(CPPRJ_ENABLE_ASAN)
    if(MSVC)
        string(REGEX REPLACE " ?/RTC[1csu]*" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        target_compile_options(rendering_sandbox PRIVATE /fsanitize=address)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(rendering_sandbox PRIVATE
            -fsanitize=address
            -fno-omit-frame-pointer
        )
        target_link_options(rendering_sandbox PRIVATE
            -fsanitize=address
        )
    else()
        message(FATAL_ERROR "CPPRJ_ENABLE_ASAN is not supported for ${CMAKE_CXX_COMPILER_ID}.")
    endif()
endif()
