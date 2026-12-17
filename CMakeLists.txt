cmake_minimum_required(VERSION 3.25)

project(VolumetricsRenderer VERSION 0.1.0
    DESCRIPTION "A C++20 DirectX 12 scene and volumetric rendering learning project"
    LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Volumetrics Renderer currently requires Windows and DirectX 12.")
endif()

# Explicit project-header dependencies keep incremental builds correct even when
# localized MSVC /showIncludes output is decoded differently by Rider and Ninja.
# This small project accepts rebuilding all consumers when a project header changes.
file(GLOB_RECURSE project_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")

option(VR_ENABLE_ASAN "Enable AddressSanitizer (requires the matching compiler runtime)" OFF)
option(VR_ENABLE_GPU_TESTS "Build and register the hidden-window DirectX smoke test" OFF)

if(VR_ENABLE_ASAN AND MSVC)
    string(REGEX REPLACE " ?/RTC[1csu]*" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

function(vr_configure_target target)
    get_target_property(target_sources ${target} SOURCES)
    set_property(SOURCE ${target_sources} APPEND PROPERTY OBJECT_DEPENDS "${project_headers}")
    target_compile_features(${target} PUBLIC cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /EHsc /Zc:__cplusplus)
        if(VR_ENABLE_ASAN)
            target_compile_options(${target} PRIVATE /fsanitize=address)
            target_link_options(${target} PRIVATE /INCREMENTAL:NO)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(VR_ENABLE_ASAN)
            target_compile_options(${target} PRIVATE -fsanitize=address -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address)
        endif()
    endif()
endfunction()

# CPU modules can be exercised without creating a window or a D3D12 device.
add_subdirectory(third_party/mikktspace)

add_library(scene_core STATIC
    src/assets/density_volume.cpp
    src/assets/asset_cache.cpp
    src/assets/gltf_import.cpp
    src/assets/mesh_tangents.cpp
    src/assets/mesh_tangent_cache.cpp
    src/assets/cgltf_impl.cpp
    src/assets/procedural_assets.cpp
    src/math/transforms.cpp
    src/scene/scene.cpp
    src/scene/startup_settings.cpp)
target_include_directories(scene_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(scene_core PRIVATE mikktspace)
target_include_directories(scene_core SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cgltf")
vr_configure_target(scene_core)

# Keep shader source editable as HLSL, but embed it so the executable works
# from any working directory. Editing the HLSL causes CMake to regenerate it.
set(scene_shader "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.hlsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${scene_shader}")
file(READ "${scene_shader}" SCENE_SHADER_SOURCE)

# Fullscreen scene output
set(fullscreen_shader "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fullscreenVS.hlsl")
set(scene_output_shader "${CMAKE_CURRENT_SOURCE_DIR}/shaders/sceneOutputPS.hlsl")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${fullscreen_shader}" "${scene_output_shader}")

file(READ "${fullscreen_shader}" FULLSCREEN_SHADER_SOURCE)
file(READ "${scene_output_shader}" SCENE_OUTPUT_SHADER_SOURCE)
set(shadow_preview_shader "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadowDepthPreviewPS.hlsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shadow_preview_shader}")
file(READ "${shadow_preview_shader}" SHADOW_PREVIEW_SHADER_SOURCE)
# / Fullscreen scene output

configure_file(cmake/scene_shader_source.h.in generated/scene_shader_source.h @ONLY)
set_property(SOURCE src/renderer/renderer_pipeline.cpp APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_BINARY_DIR}/generated/scene_shader_source.h")

add_library(renderer_dx12 STATIC
    src/assets/texture_mips.cpp
    src/renderer/dx12_helpers.cpp
    src/renderer/renderer.cpp
    src/renderer/renderer_constants.cpp
    src/renderer/renderer_pipeline.cpp
    src/renderer/renderer_resources.cpp)
target_sources(renderer_dx12 PRIVATE src/renderer/renderer_shadow.cpp src/renderer/renderer_textures.cpp src/renderer/renderer_readback.cpp src/renderer/renderer_density.cpp)
target_include_directories(renderer_dx12 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(renderer_dx12 PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(renderer_dx12 PUBLIC scene_core d3d12 d3dcompiler dxgi windowscodecs ole32)
vr_configure_target(renderer_dx12)

add_executable(volumetrics_renderer WIN32 src/platform/windows_app.cpp src/platform/window_aspect.cpp)
target_link_libraries(volumetrics_renderer PRIVATE renderer_dx12 gdi32)
vr_configure_target(volumetrics_renderer)

# Stage settings and all scene assets on every build, including newly added GLBs.
add_custom_target(renderer_scene_asset
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:volumetrics_renderer>/assets/scenes"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/scenes"
            "$<TARGET_FILE_DIR:volumetrics_renderer>/assets/scenes"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/settings.ini"
            "$<TARGET_FILE_DIR:volumetrics_renderer>/settings.ini"
        VERBATIM)
add_dependencies(volumetrics_renderer renderer_scene_asset)

# Compatibility for old IDE build-target selections; the executable has the new name.
add_custom_target(directx_sandbox DEPENDS volumetrics_renderer)

include(CTest)
if(BUILD_TESTING)
    add_executable(density_volume_tests tests/density_volume_tests.cpp)
    target_link_libraries(density_volume_tests PRIVATE scene_core)
    vr_configure_target(density_volume_tests)
    add_test(NAME density_volume COMMAND density_volume_tests)
    add_executable(startup_settings_tests tests/startup_settings_tests.cpp)
    target_link_libraries(startup_settings_tests PRIVATE scene_core)
    vr_configure_target(startup_settings_tests)
    add_test(NAME startup_settings COMMAND startup_settings_tests)
    add_executable(renderer_core_tests tests/scene_tests.cpp)
    target_link_libraries(renderer_core_tests PRIVATE scene_core)
    vr_configure_target(renderer_core_tests)
    add_dependencies(renderer_core_tests renderer_scene_asset)
    add_test(NAME renderer_core COMMAND renderer_core_tests)
    add_executable(gltf_import_tests tests/gltf_import_tests.cpp)
    target_link_libraries(gltf_import_tests PRIVATE scene_core)
    vr_configure_target(gltf_import_tests)
    add_dependencies(gltf_import_tests renderer_scene_asset)
    add_test(NAME gltf_import COMMAND gltf_import_tests)
    add_executable(mesh_tangent_cache_tests tests/mesh_tangent_cache_tests.cpp)
    target_link_libraries(mesh_tangent_cache_tests PRIVATE scene_core)
    vr_configure_target(mesh_tangent_cache_tests)
    add_test(NAME mesh_tangent_cache COMMAND mesh_tangent_cache_tests)
    add_executable(texture_mip_cache_tests tests/texture_mip_cache_tests.cpp)
    target_link_libraries(texture_mip_cache_tests PRIVATE renderer_dx12)
    vr_configure_target(texture_mip_cache_tests)
    add_dependencies(texture_mip_cache_tests renderer_scene_asset)
    add_test(NAME texture_mip_cache COMMAND texture_mip_cache_tests)
    add_executable(window_resize_tests tests/window_resize_tests.cpp src/platform/window_aspect.cpp)
    target_include_directories(window_resize_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_definitions(window_resize_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(window_resize_tests PRIVATE user32)
    vr_configure_target(window_resize_tests)
    add_test(NAME window_resize COMMAND window_resize_tests)
    if(VR_ENABLE_GPU_TESTS)
        add_executable(shafts_comparison tests/shafts_comparison.cpp)
        target_link_libraries(shafts_comparison PRIVATE renderer_dx12)
        vr_configure_target(shafts_comparison)
        add_dependencies(shafts_comparison renderer_scene_asset)
        add_test(NAME shafts_comparison COMMAND shafts_comparison)
        set_tests_properties(shafts_comparison PROPERTIES LABELS gpu TIMEOUT 120)
        add_executable(renderer_smoke tests/renderer_smoke.cpp tests/fog_shadow_reference.cpp tests/shafts_scene_smoke.cpp)
        # The independent full-image CPU shadow quadrature is numerical reference work.
        # Optimize that translation unit so debug GPU checks remain practical.
        if(MSVC)
            set_source_files_properties(tests/fog_shadow_reference.cpp PROPERTIES COMPILE_OPTIONS "/Ob2")
        endif()
        target_link_libraries(renderer_smoke PRIVATE renderer_dx12)
        vr_configure_target(renderer_smoke)
        add_dependencies(renderer_smoke renderer_scene_asset)
        add_test(NAME renderer_gpu_smoke COMMAND renderer_smoke)
        set_tests_properties(renderer_gpu_smoke PROPERTIES LABELS gpu TIMEOUT 180)
        add_executable(window_startup_tests tests/window_startup_tests.cpp)
        target_compile_definitions(window_startup_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
        target_link_libraries(window_startup_tests PRIVATE user32)
        vr_configure_target(window_startup_tests)
        add_dependencies(window_startup_tests volumetrics_renderer)
        add_test(NAME window_startup COMMAND window_startup_tests)
        set_tests_properties(window_startup PROPERTIES LABELS gpu TIMEOUT 120)
    endif()
endif()
