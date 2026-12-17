#pragma once

#include "renderer/gpu_types.h"
#include "assets/gltf_import.h"
#include "assets/density_volume.h"

#include <array>
#include <cstdint>
#include <vector>

namespace vr
{
// Owns GPU resources. DrawItem pointers borrow mesh members, so this object
// intentionally cannot be copied or moved.
class Renderer
{
public:
    // Interactive startup uses authored lighting presets; regression fixtures retain mode0.
    explicit Renderer(bool use_scene_lighting = false) : use_scene_lighting_(use_scene_lighting)
    {
        if (use_scene_lighting)
        {
            density_uniform_ = true;
            density_frequency_ = 2.0f; // Next F returns to noise4.
        }
    }
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) = delete;
    Renderer& operator=(Renderer&&) = delete;
    ~Renderer();
    void initialize(HWND window);
    // Complete initial GPU drawing before revealing the startup window.
    void render_first_frame();
    void render(const InputState& input);
    std::uint32_t shaft_experiment_mode() const { return shaft_experiment_mode_; }
    const char* shaft_experiment_title() const;
    void resize(UINT width, UINT height);
    // Returns false when the debug layer is unavailable; throws on recorded errors.
    bool validate_debug_layer();
    // Diagnostic readback; waits for the GPU. Not used by the interactive render loop.
    std::vector<float> read_shadow_depth();
    std::vector<float> read_spot_shadow_depth();
    std::vector<float> read_camera_depth();
    std::vector<float> read_density_volume();
    // CPU snapshot for independent diagnostic references; does not execute a shader.
    FrameShaderConstants diagnostic_frame_constants() const
    {
        return make_frame_shader_constants(scene_.camera_frame());
    }
    // RGBA floats decoded from the scene target; values above 1 are preserved.
    std::vector<float> read_scene_color();
    std::vector<std::uint8_t> read_presented_color();

private:
    bool use_scene_lighting_ = false;
    std::uint32_t shaft_experiment_mode_ = 0;
    std::array<float, 3> ray_color_{1.0f, 1.0f, 1.0f};
    float ray_softness_ = 0.0f;
    float ray_width_ = 1.0f;
    std::array<float, 2> ray_falloff_{1.0f, 1.0f};
    std::array<float, 4> ray_glow_{};
    bool was_shaft_experiment_key_down_ = false;
    SpotLight experiment_spot_{};
    SpotLight default_experiment_spot_{};
    bool was_experiment_spot_key_down_ = false;
    bool spot_shadows_enabled_ = true;
    bool was_spot_shadow_key_down_ = false;
    void update_spot_experiment(const InputState& input);
    void create_density_texture();
    ComPtr<ID3D12Resource> density_texture_;
    UINT density_srv_index_ = 0;
    UINT density_slice_index_ = density_texture_size / 2;
    float density_frequency_ = density_noise_frequency;
    bool density_uniform_ = false; // F adds a constant-density mode after noise frequency2.
    bool was_density_frequency_key_down_ = false;
    std::uint32_t density_octave_count_ = 1;
    bool was_density_octaves_key_down_ = false;
    double fog_scroll_offset_ = 0.0; // Normalized texture displacement, modulo one tile.
    bool fog_animation_enabled_ = false;
    bool was_fog_animation_key_down_ = false;
    FogOpticsConstants fog_optics_{};
    float fog_light_multiplier_ = default_fog_light_multiplier;
    bool density_slice_preview_enabled_ = false;
    bool was_density_slice_key_down_ = false;
    bool was_density_slice_previous_down_ = false;
    bool was_density_slice_next_down_ = false;
    ComPtr<ID3D12PipelineState> density_slice_pipeline_state_;
    std::vector<std::uint8_t> read_texture(ID3D12Resource* texture, D3D12_RESOURCE_STATES state);
    UINT last_presented_buffer_ = 0;
    bool hdr_debug_enabled_ = false;
    bool was_hdr_debug_key_down_ = false;
    bool ray_preview_enabled_ = false;
    FogBoxConstants fog_box_constants_{};
    bool fog_interval_preview_enabled_ = false;
    bool was_fog_interval_preview_key_down_ = false;
    bool was_ray_preview_key_down_ = false;
    bool camera_depth_preview_enabled_ = false;
    bool was_camera_depth_preview_key_down_ = false;
    ComPtr<ID3D12PipelineState> copy_pipeline_state_;
    ComPtr<ID3D12PipelineState> camera_depth_preview_pipeline_state_;
    void create_shadow_resources();
    void render_shadow_depth(bool spotlight = false);
    void draw_shadow_preview(D3D12_CPU_DESCRIPTOR_HANDLE target);
    static constexpr UINT shadow_map_size = 2048;
    ComPtr<ID3D12Resource> shadow_depth_;
    ComPtr<ID3D12Resource> spot_shadow_depth_;
    ComPtr<ID3D12DescriptorHeap> shadow_dsv_heap_;
    ComPtr<ID3D12PipelineState> shadow_pipeline_state_;
    ComPtr<ID3D12PipelineState> shadow_preview_pipeline_state_;
    float scene_bounds_min_[3]{};
    float scene_bounds_max_[3]{};
    bool shadow_preview_enabled_ = false;
    bool was_shadow_preview_key_down_ = false;
    void read_initial_window_size(HWND window);
    ComPtr<IDXGIFactory4> create_dxgi_factory_with_optional_debug_layer();
    void create_d3d12_device();
    void create_direct_command_queue();
    void create_swap_chain_for_window(IDXGIFactory4* factory, HWND window);
    void create_window_size_dependent_resources();
    void create_scene_mesh_resources();
    void create_scene_draw_items();
    void create_scene_texture_resources();
    void create_material_textures();
    std::filesystem::path texture_cache_directory_;
    void bind_material(UINT draw_index);
    ComPtr<ID3D12Resource> upload_material_texture(const ImportedImage& image);
    void create_scene_constant_buffers();
    void create_gpu_synchronization_objects();
    void create_scene_target_srvs();
    void create_srv_heap();
    void prepare_rtv_heap();
    void create_render_targets();
    void create_depth_stencil();
    void create_scene_color_target();
    void create_command_recording_objects();
    void create_lit_mesh_pipeline();
    void update_viewport_and_scissor();
    MeshGeometry upload_mesh_geometry(const MeshData& data);
    void create_frame_constant_buffers();
    void create_draw_constant_buffers();
    void update_draw_constants();
    FrameShaderConstants make_frame_shader_constants(const CameraFrame& frame) const;
    CameraRayConstants make_camera_ray_constants() const;
    DrawConstants make_draw_constants(
        const ObjectTransform& object,
        const Material& material) const;
    void write_frame_constants(const CameraFrame& frame);
    void write_draw_constants(
        UINT draw_index,
        const ObjectTransform& object,
        const Material& material);
    ID3D12PipelineState* current_pipeline_state() const;
    void create_fence();
    void wait_for_gpu();
    void signal_current_frame_resources();
    void wait_for_current_frame_resources();
    void wait_for_fence_value(std::uint64_t value_to_wait_for);
    D3D12_CPU_DESCRIPTOR_HANDLE current_render_target_view() const;
    D3D12_CPU_DESCRIPTOR_HANDLE current_depth_stencil_view() const;
    D3D12_CPU_DESCRIPTOR_HANDLE scene_color_target_view() const;
    
    FrameResources& current_frame_resources();
    const FrameResources& current_frame_resources() const;
    void create_mapped_constant_buffer(UINT64 byte_count, ComPtr<ID3D12Resource>& buffer, std::uint8_t*& mapped_bytes);

    ComPtr<ID3D12PipelineState> fullscreen_pipeline_state_;
    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> command_queue_;
    ComPtr<IDXGISwapChain3> swap_chain_;
    ComPtr<ID3D12DescriptorHeap> rtv_heap_;
    ComPtr<ID3D12DescriptorHeap> dsv_heap_;
    ComPtr<ID3D12DescriptorHeap> srv_heap_;
    ComPtr<ID3D12DescriptorHeap> material_sampler_heap_;
    std::vector<ComPtr<ID3D12Resource>> material_textures_;
    std::vector<ImportedImage> pending_images_;
    std::array<ComPtr<ID3D12Resource>, frame_count> render_targets_;
    ComPtr<ID3D12Resource> depth_stencil_;
    ComPtr<ID3D12Resource> scene_color_;
    // Existing #3F3F3F display gray unless overridden by the scene's INI.
    float clear_color_[4] = {0.052306545f, 0.052306545f, 0.052306545f, 1.0f};
    std::array<FrameResources, frame_count> frame_resources_;
    ComPtr<ID3D12GraphicsCommandList> command_list_;
    ComPtr<ID3D12RootSignature> root_signature_;
    ComPtr<ID3D12PipelineState> back_cull_pipeline_state_;
    ComPtr<ID3D12PipelineState> no_cull_pipeline_state_;
    std::vector<MeshGeometry> scene_meshes_;
    std::vector<DrawItem> draw_items_;
    ComPtr<ID3D12Fence> fence_;
    D3D12_VIEWPORT viewport_{};
    D3D12_RECT scissor_rect_{};
    HANDLE fence_event_ = nullptr;
    std::uint64_t next_fence_value_ = 0;
    UINT frame_index_ = 0;
    UINT current_width_ = window_width;
    UINT current_height_ = window_height;
    UINT rtv_descriptor_size_ = 0;
    bool is_minimized_ = false;
    Scene scene_;
};
}
