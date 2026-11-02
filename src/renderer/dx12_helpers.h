#pragma once

#include <d3d12.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace vr
{
void throw_if_failed(HRESULT result, const char* message);
D3D12_RESOURCE_BARRIER transition_barrier(ID3D12Resource* resource,
    D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);
Microsoft::WRL::ComPtr<ID3DBlob> compile_shader(const char* source, const char* entry_point, const char* target);
}
