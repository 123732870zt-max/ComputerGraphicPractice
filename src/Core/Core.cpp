#include "Core/Core.h"
#include <cstring>
#include <fstream>
#include <vector>

template <typename T> static void SafeRelease(T*& p) { if (p) { p->Release(); p = nullptr; } }

// CPU-GPU fence sync 
// GPU 围栏同步


bool GPUFence::create(ID3D12Device5* dev)
{
    value = 0;
    if (FAILED(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) return false;
    return (eventHandle = CreateEventA(NULL, FALSE, FALSE, NULL)) != nullptr;
}
void GPUFence::signal(ID3D12CommandQueue* q) { if (fence && q) q->Signal(fence, ++value); }
void GPUFence::wait()
{
    if (fence && eventHandle && fence->GetCompletedValue() < value)
    {
        fence->SetEventOnCompletion(value, eventHandle);
        WaitForSingleObject(eventHandle, INFINITE);
    }
}
void GPUFence::release() { if (eventHandle) { CloseHandle(eventHandle); eventHandle = nullptr; } SafeRelease(fence); }

bool DescriptorHeap::init(ID3D12Device5* dev, int num)
{
    D3D12_DESCRIPTOR_HEAP_DESC d = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, (UINT)num, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
    if (FAILED(dev->CreateDescriptorHeap(&d, IID_PPV_ARGS(&heap)))) return false;
    cpuHandle = heap->GetCPUDescriptorHandleForHeapStart();
    gpuHandle = heap->GetGPUDescriptorHandleForHeapStart();
    incrementSize = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    used = 0; capacity = num;
    return true;
}

D3D12_CPU_DESCRIPTOR_HANDLE DescriptorHeap::getNextCPUHandle()
{
    if (used > 0) cpuHandle.ptr += incrementSize;
    used++;
    return cpuHandle;
}
void DescriptorHeap::release() { SafeRelease(heap); used = capacity = 0; }

// Asset path lookup 
// 资源路径解析

std::string Core::resolveAssetPath(const std::string& rel)
{
    if (std::ifstream(rel, std::ios::binary).good()) return rel;
    char exe[MAX_PATH] = {};
    if (GetModuleFileNameA(NULL, exe, MAX_PATH) > 0)
    {
        std::string dir(exe);
        size_t pos = dir.find_last_of("\\/");
        if (pos != std::string::npos)
        {
            dir = dir.substr(0, pos + 1);
            if (std::ifstream(dir + rel, std::ios::binary).good()) return dir + rel;
            if (std::ifstream(dir + "..\\..\\" + rel, std::ios::binary).good()) return dir + "..\\..\\" + rel;
        }
    }
    return rel;
}

ID3D12Resource* Core::createBuffer(UINT64 byteSize, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES initialState) const
{
    D3D12_HEAP_PROPERTIES hp = { heapType, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1 };
    D3D12_RESOURCE_DESC d = { D3D12_RESOURCE_DIMENSION_BUFFER, 0, byteSize, 1, 1, 1, DXGI_FORMAT_UNKNOWN, { 1, 0 }, D3D12_TEXTURE_LAYOUT_ROW_MAJOR, D3D12_RESOURCE_FLAG_NONE };
    ID3D12Resource* res = nullptr;
    return SUCCEEDED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, initialState, NULL, IID_PPV_ARGS(&res))) ? res : nullptr;
}



// DX12 init: Debug layer, adapter, queues, swapchain, RTV/DSV, viewport 
// DX12 核心六步初始化


bool Core::init(HWND hwnd, int _width, int _height)
{
    width = _width; height = _height;
    UINT dxgiFlags = 0;
#ifdef _DEBUG
    ID3D12Debug1* dbg = nullptr;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg)))) { dbg->EnableDebugLayer(); dbg->Release(); dxgiFlags = DXGI_CREATE_FACTORY_DEBUG; }
#endif

    IDXGIFactory6* factory = nullptr;
    if (FAILED(CreateDXGIFactory2(dxgiFlags, IID_PPV_ARGS(&factory)))) return false;

    IDXGIAdapter1* cur = nullptr;
    unsigned long long maxVRAM = 0;
    for (UINT i = 0; factory->EnumAdapters1(i, &cur) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        DXGI_ADAPTER_DESC1 desc{}; cur->GetDesc1(&desc);
        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
            SUCCEEDED(D3D12CreateDevice(cur, D3D_FEATURE_LEVEL_12_1, __uuidof(ID3D12Device), NULL)) &&
            (!adapter || desc.DedicatedVideoMemory > maxVRAM))
        {
            SafeRelease(adapter); adapter = cur; maxVRAM = desc.DedicatedVideoMemory;
        }
        else cur->Release();
    }
    if (!adapter || FAILED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_12_1, IID_PPV_ARGS(&device)))) { factory->Release(); return false; }

    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;  if (FAILED(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&graphicsQueue)))) { factory->Release(); return false; }
    qd.Type = D3D12_COMMAND_LIST_TYPE_COPY;    if (FAILED(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&copyQueue)))) { factory->Release(); return false; }
    qd.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE; if (FAILED(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&computeQueue)))) { factory->Release(); return false; }

    DXGI_SWAP_CHAIN_DESC1 sc = {};
    sc.Width = width; sc.Height = height; sc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sc.SampleDesc.Count = 1; sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc.BufferCount = kFrameCount; sc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    IDXGISwapChain1* sc1 = nullptr;
    if (FAILED(factory->CreateSwapChainForHwnd(graphicsQueue, hwnd, &sc, NULL, NULL, &sc1))) { factory->Release(); return false; }
    factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    HRESULT hr = sc1->QueryInterface(IID_PPV_ARGS(&swapchain));
    sc1->Release(); factory->Release();
    if (FAILED(hr)) return false;

    for (unsigned int i = 0; i < kFrameCount; ++i)
    {
        if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&graphicsCommandAllocator[i]))) ||
            FAILED(device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&graphicsCommandList[i]))) ||
            !graphicsQueueFence[i].create(device))
            return false;
    }

    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapD = { D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kFrameCount, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
    if (FAILED(device->CreateDescriptorHeap(&rtvHeapD, IID_PPV_ARGS(&backbufferHeap)))) return false;
    rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE rtvH = backbufferHeap->GetCPUDescriptorHandleForHeapStart();
    D3D12_RENDER_TARGET_VIEW_DESC rtvD = { DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, D3D12_RTV_DIMENSION_TEXTURE2D, {} };
    for (unsigned int i = 0; i < kFrameCount; ++i)
    {
        if (FAILED(swapchain->GetBuffer(i, IID_PPV_ARGS(&backbuffers[i])))) return false;
        device->CreateRenderTargetView(backbuffers[i], &rtvD, rtvH);
        rtvH.ptr += rtvDescriptorSize;
    }

    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapD = { D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
    if (FAILED(device->CreateDescriptorHeap(&dsvHeapD, IID_PPV_ARGS(&dsvHeap)))) return false;
    dsvHandle = dsvHeap->GetCPUDescriptorHandleForHeapStart();
    D3D12_HEAP_PROPERTIES defHp = { D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1 };
    D3D12_RESOURCE_DESC dsvRes = { D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, (UINT64)width, (UINT)height, 1, 1, DXGI_FORMAT_D32_FLOAT, { 1, 0 }, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL };
    D3D12_CLEAR_VALUE dsvClear = { DXGI_FORMAT_D32_FLOAT, {} }; dsvClear.DepthStencil.Depth = 1.0f;
    if (FAILED(device->CreateCommittedResource(&defHp, D3D12_HEAP_FLAG_NONE, &dsvRes, D3D12_RESOURCE_STATE_DEPTH_WRITE, &dsvClear, IID_PPV_ARGS(&dsv)))) return false;
    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = { DXGI_FORMAT_D32_FLOAT, D3D12_DSV_DIMENSION_TEXTURE2D, D3D12_DSV_FLAG_NONE, {} };
    device->CreateDepthStencilView(dsv, &dsvDesc, dsvHandle);

    viewport = { 0, 0, (float)width, (float)height, 0, 1 };
    scissorRect = { 0, 0, width, height };
    if (!createRootSignature() || !srvHeap.init(device, 16384)) return false;

    isInitialized = true;
    return true;
}



// Root signature & 4 static samplers 
// 全局根签名与 4 个静态采样器
bool Core::createRootSignature()
{
    D3D12_DESCRIPTOR_RANGE texRange = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 8, 0, 0, D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND };
    D3D12_DESCRIPTOR_RANGE shdRange = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 8, 0, D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND };
    D3D12_ROOT_PARAMETER params[4] = {};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; params[2].DescriptorTable = { 1, &texRange }; params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; params[3].DescriptorTable = { 1, &shdRange }; params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samplers[4] = {};
    samplers[0].Filter = D3D12_FILTER_ANISOTROPIC;
    samplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samplers[0].MaxAnisotropy = 16;
    samplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    samplers[0].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK;
    samplers[0].MaxLOD = D3D12_FLOAT32_MAX;
    samplers[0].ShaderRegister = 0;
    samplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    samplers[1] = samplers[0];
    samplers[1].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    samplers[1].MaxAnisotropy = 1;
    samplers[1].MaxLOD = 0.0f;
    samplers[1].ShaderRegister = 1;

    samplers[2] = samplers[0];
    samplers[2].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samplers[2].AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[2].AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[2].AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[2].MaxAnisotropy = 1;
    samplers[2].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
    samplers[2].ShaderRegister = 2;

    samplers[3] = samplers[0];
    samplers[3].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samplers[3].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[3].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[3].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[3].MaxAnisotropy = 1;
    samplers[3].ShaderRegister = 3;

    D3D12_ROOT_SIGNATURE_DESC desc = { 4, params, 4, samplers, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
    ID3DBlob* ser = nullptr, * err = nullptr;
    HRESULT hr = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &ser, &err);
    if (err) { OutputDebugStringA((const char*)err->GetBufferPointer()); err->Release(); }
    if (FAILED(hr) || !ser) { SafeRelease(ser); return false; }
    hr = device->CreateRootSignature(0, ser->GetBufferPointer(), ser->GetBufferSize(), IID_PPV_ARGS(&rootSignature));
    ser->Release();
    return SUCCEEDED(hr);
}

// Per-frame command list & render pass lifecycle 
// 每帧命令列表与渲染生命周期

void Core::resetCommandList() { unsigned int i = frameIndex(); graphicsCommandAllocator[i]->Reset(); graphicsCommandList[i]->Reset(graphicsCommandAllocator[i], NULL); }
void Core::runCommandList() { getCommandList()->Close(); ID3D12CommandList* l[] = { getCommandList() }; graphicsQueue->ExecuteCommandLists(1, l); }
void Core::flushGraphicsQueue() { if (graphicsQueue) { graphicsQueueFence[0].signal(graphicsQueue); graphicsQueueFence[0].wait(); } }

void Core::beginFrame(float r, float g, float b, float a)
{
    unsigned int idx = frameIndex();
    graphicsQueueFence[idx].wait();
    resetCommandList();
    Barrier::add(backbuffers[idx], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET, getCommandList());
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = backbufferHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)idx * rtvDescriptorSize;
    float col[4] = { r, g, b, a };
    getCommandList()->OMSetRenderTargets(1, &rtv, FALSE, &dsvHandle);
    getCommandList()->ClearRenderTargetView(rtv, col, 0, NULL);
    getCommandList()->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
}

void Core::bindBackbuffer(bool bindDepth)
{
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = backbufferHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)frameIndex() * rtvDescriptorSize;
    getCommandList()->OMSetRenderTargets(1, &rtv, FALSE, bindDepth ? &dsvHandle : NULL);
}

void Core::beginRenderPass()
{
    auto* cmd = getCommandList();
    cmd->RSSetViewports(1, &viewport);
    cmd->RSSetScissorRects(1, &scissorRect);
    cmd->SetGraphicsRootSignature(rootSignature);
    cmd->SetDescriptorHeaps(1, &srvHeap.heap);
}

void Core::finishFrame()
{
    unsigned int idx = frameIndex();
    Barrier::add(backbuffers[idx], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT, getCommandList());
    runCommandList();
    graphicsQueueFence[idx].signal(graphicsQueue);
    swapchain->Present(1, 0);
}


// Upload buffer and texture data 
// 通过上传资源至显存

void Core::uploadResource(ID3D12Resource* dst, const void* data, unsigned int size,
    D3D12_RESOURCE_STATES targetState, D3D12_PLACED_SUBRESOURCE_FOOTPRINT* fp)
{
    ID3D12Resource* up = createBuffer(size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    if (!up) return;
    void* ptr = nullptr; up->Map(0, NULL, &ptr); std::memcpy(ptr, data, size); up->Unmap(0, NULL);

    resetCommandList();
    auto* cmd = getCommandList();
    if (fp)
    {
        D3D12_TEXTURE_COPY_LOCATION s = { up, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT }; s.PlacedFootprint = *fp;
        D3D12_TEXTURE_COPY_LOCATION d = { dst, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX }; d.SubresourceIndex = 0;
        cmd->CopyTextureRegion(&d, 0, 0, 0, &s, NULL);
    }
    else cmd->CopyBufferRegion(dst, 0, up, 0, size);

    Barrier::add(dst, D3D12_RESOURCE_STATE_COPY_DEST, targetState, cmd);
    runCommandList();
    flushGraphicsQueue();
    up->Release();
}

// Flush GPU, release COM objects cleanly 
// 同步退出释放

void Core::shutdown()
{
    if (!isInitialized && !device) return;
    flushGraphicsQueue();
    srvHeap.release(); SafeRelease(rootSignature); SafeRelease(dsv); SafeRelease(dsvHeap); SafeRelease(backbufferHeap);
    for (unsigned int i = 0; i < kFrameCount; ++i)
    {
        SafeRelease(backbuffers[i]); SafeRelease(graphicsCommandList[i]); SafeRelease(graphicsCommandAllocator[i]);
        graphicsQueueFence[i].release();
    }
    SafeRelease(swapchain); SafeRelease(graphicsQueue); SafeRelease(copyQueue); SafeRelease(computeQueue);
#ifdef _DEBUG
    ID3D12DebugDevice* dd = nullptr;
    if (device && SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dd))))
    {
        dd->ReportLiveDeviceObjects(D3D12_RLDO_DETAIL | D3D12_RLDO_IGNORE_INTERNAL);
        dd->Release();
    }
#endif
    SafeRelease(device); SafeRelease(adapter);
    isInitialized = false;
}

