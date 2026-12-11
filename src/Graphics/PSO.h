#pragma once

// Headers and pipeline state mode 
// 头文件与管线状态模式


#include "Core/Core.h"
#include <string>
#include <unordered_map>

enum class PSOMode
{
    Opaque,
    AlphaTest,
    Skybox,
    WaterBlend,
    ParticleAdditive,
    ShadowOpaque,
    ShadowAlphaTest,
    Wireframe,
    PostProcess
};

// PSOManager that builds, binds, and releases DX12 graphics pipeline states 
// DX12 图形管线状态管理器
class PSOManager
{
public:
    std::unordered_map<std::string, ID3D12PipelineState*> psos;
    bool useMRT = true;

    ~PSOManager() { release(); }

    bool createPSO(Core* core, const std::string& name, ID3DBlob* vs, ID3DBlob* ps,
        D3D12_INPUT_LAYOUT_DESC layout, PSOMode mode = PSOMode::Opaque)
    {
        if (psos.find(name) != psos.end())
        {
            return true;
        }

        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
        desc.InputLayout = layout;
        desc.pRootSignature = core->rootSignature;
        if (vs) desc.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        if (ps) desc.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };

        D3D12_RASTERIZER_DESC rasterDesc = {};
        rasterDesc.FillMode = D3D12_FILL_MODE_SOLID;
        rasterDesc.CullMode = D3D12_CULL_MODE_BACK;
        rasterDesc.FrontCounterClockwise = FALSE;
        rasterDesc.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
        rasterDesc.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
        rasterDesc.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
        rasterDesc.DepthClipEnable = TRUE;
        rasterDesc.MultisampleEnable = FALSE;
        rasterDesc.AntialiasedLineEnable = FALSE;
        rasterDesc.ForcedSampleCount = 0;
        rasterDesc.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;

        if (mode == PSOMode::AlphaTest || mode == PSOMode::WaterBlend || mode == PSOMode::ParticleAdditive ||
            mode == PSOMode::ShadowAlphaTest || mode == PSOMode::Wireframe || mode == PSOMode::PostProcess)
        {
            rasterDesc.CullMode = D3D12_CULL_MODE_NONE;
        }
        else if (mode == PSOMode::Skybox)
        {
            rasterDesc.CullMode = D3D12_CULL_MODE_FRONT;
        }

        if (mode == PSOMode::ShadowOpaque || mode == PSOMode::ShadowAlphaTest)
        {
            rasterDesc.DepthBias = 100;
            rasterDesc.SlopeScaledDepthBias = 1.5f;
        }
        desc.RasterizerState = rasterDesc;

        D3D12_DEPTH_STENCIL_DESC depthStencilDesc = {};
        depthStencilDesc.DepthEnable = TRUE;
        depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        depthStencilDesc.StencilEnable = FALSE;

        if (mode == PSOMode::Skybox)
        {
            depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
            depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        }
        else if (mode == PSOMode::WaterBlend || mode == PSOMode::ParticleAdditive)
        {
            depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
        }
        else if (mode == PSOMode::Wireframe)
        {
            depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        }
        else if (mode == PSOMode::PostProcess)
        {
            depthStencilDesc.DepthEnable = FALSE;
            depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
        }
        desc.DepthStencilState = depthStencilDesc;

        D3D12_BLEND_DESC blendDesc = {};
        blendDesc.AlphaToCoverageEnable = FALSE;
        blendDesc.IndependentBlendEnable = (mode == PSOMode::WaterBlend || mode == PSOMode::ParticleAdditive) ? TRUE : FALSE;

        D3D12_RENDER_TARGET_BLEND_DESC defaultRT = {};
        defaultRT.BlendEnable = FALSE;
        defaultRT.LogicOpEnable = FALSE;
        defaultRT.SrcBlend = D3D12_BLEND_ONE;
        defaultRT.DestBlend = D3D12_BLEND_ZERO;
        defaultRT.BlendOp = D3D12_BLEND_OP_ADD;
        defaultRT.SrcBlendAlpha = D3D12_BLEND_ONE;
        defaultRT.DestBlendAlpha = D3D12_BLEND_ZERO;
        defaultRT.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        defaultRT.LogicOp = D3D12_LOGIC_OP_NOOP;
        defaultRT.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

        for (int i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
        {
            blendDesc.RenderTarget[i] = defaultRT;
        }
        if (mode == PSOMode::WaterBlend || mode == PSOMode::ParticleAdditive)
        {
            blendDesc.RenderTarget[0].BlendEnable = TRUE;
            blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
            blendDesc.RenderTarget[0].DestBlend = (mode == PSOMode::ParticleAdditive) ? D3D12_BLEND_ONE : D3D12_BLEND_INV_SRC_ALPHA;
            for (int i = 1; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
            {
                blendDesc.RenderTarget[i].BlendEnable = FALSE;
                blendDesc.RenderTarget[i].RenderTargetWriteMask = 0;
            }
        }
        desc.BlendState = blendDesc;

        desc.SampleMask = UINT_MAX;
        desc.PrimitiveTopologyType = (mode == PSOMode::Wireframe) ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE : D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;

        if (mode == PSOMode::ShadowOpaque || mode == PSOMode::ShadowAlphaTest)
        {
            desc.NumRenderTargets = 0;
            desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        }
        else if (mode == PSOMode::PostProcess)
        {
            desc.NumRenderTargets = 1;
            desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            desc.DSVFormat = DXGI_FORMAT_UNKNOWN;
        }
        else if (!useMRT)
        {
            desc.NumRenderTargets = 1;
            desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        }
        else
        {
            desc.NumRenderTargets = 2;
            desc.RTVFormats[0] = DXGI_FORMAT_R32G32B32A32_FLOAT;
            desc.RTVFormats[1] = DXGI_FORMAT_R32G32B32A32_FLOAT;
            desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        }

        ID3D12PipelineState* pso = nullptr;
        HRESULT hr = core->device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pso));
        if (FAILED(hr)) return false;

        psos.insert({ name, pso });
        return true;
    }

    void bind(Core* core, const std::string& name)
    {
        auto it = psos.find(name);
        if (it != psos.end()) core->getCommandList()->SetPipelineState(it->second);
    }

    void release()
    {
        for (auto& kv : psos) if (kv.second) kv.second->Release();
        psos.clear();
    }
};