#pragma once
#include "Core/Core.h"
#include "Core/Math.h"

class ShadowMap
{
public:
    static constexpr unsigned int kResolution = 2048;
    ID3D12Resource* depthTex = nullptr;
    ID3D12DescriptorHeap* dsvHeap = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle{};
    D3D12_VIEWPORT viewport{};
    D3D12_RECT scissorRect{};
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    int srvHeapOffset = -1;

    ~ShadowMap() { release(); }
// Create the depth texture for shadow mapping
// 创建用于阴影映射的深度纹理
    bool init(Core* core)
    {
        release();

        D3D12_HEAP_PROPERTIES heapProps = {};
        heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;
        heapProps.CreationNodeMask = 1;
        heapProps.VisibleNodeMask = 1;

        D3D12_RESOURCE_DESC texDesc = {};
        texDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        texDesc.Width = kResolution;
        texDesc.Height = kResolution;
        texDesc.DepthOrArraySize = 1;
        texDesc.MipLevels = 1;
        texDesc.Format = DXGI_FORMAT_R32_TYPELESS;
        texDesc.SampleDesc.Count = 1;
        texDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        texDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

        D3D12_CLEAR_VALUE clearVal = {};
        clearVal.Format = DXGI_FORMAT_D32_FLOAT;
        clearVal.DepthStencil.Depth = 1.0f;

        state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

        if (FAILED(core->device->CreateCommittedResource(
            &heapProps, D3D12_HEAP_FLAG_NONE, &texDesc,
            state, &clearVal, IID_PPV_ARGS(&depthTex))))
            return false;

// Create depth and shader resource views 
// 创建深度视图与着色器资源视图

        D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
        dsvHeapDesc.NumDescriptors = 1;
        dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;

        if (FAILED(core->device->CreateDescriptorHeap(
            &dsvHeapDesc, IID_PPV_ARGS(&dsvHeap))))
        {
            release();
            return false;
        }

        dsvHandle = dsvHeap->GetCPUDescriptorHandleForHeapStart();

        D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
        dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
        dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        core->device->CreateDepthStencilView(depthTex, &dsvDesc, dsvHandle);

        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Texture2D.MipLevels = 1;

        srvHeapOffset = core->srvHeap.used;

        core->device->CreateShaderResourceView(
            depthTex, &srvDesc, core->srvHeap.getNextCPUHandle());

        viewport = { 0.0f, 0.0f, (float)kResolution, (float)kResolution, 0.0f, 1.0f };
        scissorRect = { 0, 0, (LONG)kResolution, (LONG)kResolution };

        return true;
    }


    static Matrix computeLightVP(const Vec3& sunDir,
        const Vec3& focus = Vec3(0, 0, 0), float size = 56.0f)
    {
        Vec3 d = sunDir.normalize();

        Vec3 up = (std::fabs(d.y) > 0.95f)
            ? Vec3(0, 0, 1) : Vec3(0, 1, 0);

        return Matrix::orthographic(size, size, 1.0f, 110.0f)
            * Matrix::lookAt(focus + d * 42.0f, focus, up);
    }


// Manage the shadow pass and release depth resources
// 管理阴影绘制阶段并释放深度资源

    void beginPass(Core* core)
    {
        auto* cmd = core->getCommandList();

        Barrier::add(depthTex, state,
            D3D12_RESOURCE_STATE_DEPTH_WRITE, cmd);

        state = D3D12_RESOURCE_STATE_DEPTH_WRITE;

        cmd->RSSetViewports(1, &viewport);
        cmd->RSSetScissorRects(1, &scissorRect);

        cmd->SetGraphicsRootSignature(core->rootSignature);
        cmd->SetDescriptorHeaps(1, &core->srvHeap.heap);

        cmd->OMSetRenderTargets(0, NULL, FALSE, &dsvHandle);

        cmd->ClearDepthStencilView(
            dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
    }

    void endPass(Core* core)
    {
        Barrier::add(depthTex, state,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            core->getCommandList());

        state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    }

    void release()
    {
        if (depthTex) { depthTex->Release(); depthTex = nullptr; }
        if (dsvHeap) { dsvHeap->Release();  dsvHeap = nullptr; }

        srvHeapOffset = -1;
    }
};

// Create two off-screen render targets
// 创建两个离屏渲染目标

class RenderTarget
{
public:
    static constexpr unsigned int kNumTargets = 2;
    static constexpr DXGI_FORMAT kFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;

    ID3D12Resource* targets[kNumTargets] = {};
    ID3D12DescriptorHeap* rtvHeap = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandles[kNumTargets] = {};

    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    int srvHeapOffset = -1;

    ~RenderTarget() { release(); }

    bool init(Core* core, int renderTargetWidth, int renderTargetHeight)
    {
        release();

        D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
        heapDesc.NumDescriptors = kNumTargets;
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;

        if (FAILED(core->device->CreateDescriptorHeap(
            &heapDesc, IID_PPV_ARGS(&rtvHeap))))
            return false;

        UINT step = core->device->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        D3D12_CPU_DESCRIPTOR_HANDLE rtvHeapHandle =
            rtvHeap->GetCPUDescriptorHandleForHeapStart();

        D3D12_HEAP_PROPERTIES defaultHeap = {};
        defaultHeap.Type = D3D12_HEAP_TYPE_DEFAULT;
        defaultHeap.CreationNodeMask = 1;
        defaultHeap.VisibleNodeMask = 1;

// Configure texture formats, clear values and resource views
// 配置纹理格式，清除值和资源视图

        D3D12_RESOURCE_DESC textureDesc = {};
        textureDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        textureDesc.Width = (UINT64)renderTargetWidth;
        textureDesc.Height = (UINT)renderTargetHeight;
        textureDesc.DepthOrArraySize = 1;
        textureDesc.MipLevels = 1;
        textureDesc.Format = kFormat;
        textureDesc.SampleDesc.Count = 1;
        textureDesc.SampleDesc.Quality = 0;
        textureDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        textureDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

        D3D12_CLEAR_VALUE clearVal = {};
        clearVal.Format = kFormat;

        D3D12_RENDER_TARGET_VIEW_DESC rtvDesc = {};
        rtvDesc.Format = textureDesc.Format;
        rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        rtvDesc.Texture2D.MipSlice = 0;

        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Format = textureDesc.Format;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = 1;


// Create render target textures
// 创建渲染目标纹理

        state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        srvHeapOffset = core->srvHeap.used;

        for (unsigned int i = 0; i < kNumTargets; ++i)
        {
            if (FAILED(core->device->CreateCommittedResource(
                &defaultHeap, D3D12_HEAP_FLAG_NONE, &textureDesc,
                state, &clearVal, IID_PPV_ARGS(&targets[i]))))
            {
                release();
                return false;
            }

            rtvHandles[i] = rtvHeapHandle;

            core->device->CreateRenderTargetView(
                targets[i], &rtvDesc, rtvHandles[i]);

            core->device->CreateShaderResourceView(
                targets[i], &srvDesc, core->srvHeap.getNextCPUHandle());

            rtvHeapHandle.ptr += step;
        }

        return true;
    }

// Bind and clear both render targets 
// 绑定并清除两个渲染目标

    void beginPass(Core* core)
    {
        auto* cmd = core->getCommandList();

        for (unsigned int i = 0; i < kNumTargets; ++i)
        {
            Barrier::add(targets[i], state,
                D3D12_RESOURCE_STATE_RENDER_TARGET, cmd);
        }

        state = D3D12_RESOURCE_STATE_RENDER_TARGET;

        cmd->OMSetRenderTargets(
            kNumTargets, rtvHandles, FALSE, &core->dsvHandle);

        float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

        for (unsigned int i = 0; i < kNumTargets; ++i)
        {
            cmd->ClearRenderTargetView(
                rtvHandles[i], clearColor, 0, NULL);
        }

        cmd->ClearDepthStencilView(
            core->dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
    }


// Restore the back buffer and release render target resources
// 恢复后缓冲并释放渲染目标资源

    void endPass(Core* core)
    {
        auto* cmd = core->getCommandList();

        for (unsigned int i = 0; i < kNumTargets; ++i)
        {
            Barrier::add(targets[i], state,
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, cmd);
        }

        state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

        core->bindBackbuffer(false);
    }

    void release()
    {
        for (unsigned int i = 0; i < kNumTargets; ++i)
        {
            if (targets[i])
            {
                targets[i]->Release();
                targets[i] = nullptr;
            }
        }

        if (rtvHeap)
        {
            rtvHeap->Release();
            rtvHeap = nullptr;
        }

        srvHeapOffset = -1;
    }
};
