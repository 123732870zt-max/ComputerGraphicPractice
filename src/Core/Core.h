#pragma once
// DirectX 12 headers
// DirectX 12 头文件

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <string>


// Record resource state transitions
// 记录资源状态转换

class Barrier
{
public:
    static void add(ID3D12Resource* res, D3D12_RESOURCE_STATES first, D3D12_RESOURCE_STATES second, ID3D12GraphicsCommandList4* cmd)
    {
        if (first == second) return;
        D3D12_RESOURCE_BARRIER rb = {};
        rb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        rb.Transition = { res, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, first, second };
        cmd->ResourceBarrier(1, &rb);
    }
};


// CPU-GPU fence synchronization
// 通过围栏同步 CPU 和 GPU

class GPUFence
{
public:
    ID3D12Fence* fence = nullptr;
    HANDLE eventHandle = nullptr;
    UINT64 value = 0;

    bool create(ID3D12Device5* device);
    void signal(ID3D12CommandQueue* queue);
    void wait();
    void release();
};


class DescriptorHeap
{
public:
    ID3D12DescriptorHeap* heap = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle{};
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle{};
    unsigned int incrementSize = 0;
    int used = 0, capacity = 0;

    bool init(ID3D12Device5* device, int num);
    D3D12_CPU_DESCRIPTOR_HANDLE getNextCPUHandle();
    void release();
};


// DirectX 12 core manager
// DirectX 12 核心管理器
class Core
{
public:
    static constexpr unsigned int kFrameCount = 2;

    IDXGIAdapter1* adapter = nullptr;
    ID3D12Device5* device = nullptr;
    ID3D12CommandQueue* graphicsQueue = nullptr, * copyQueue = nullptr, * computeQueue = nullptr;
    IDXGISwapChain3* swapchain = nullptr;

    ID3D12CommandAllocator* graphicsCommandAllocator[kFrameCount] = {};
    ID3D12GraphicsCommandList4* graphicsCommandList[kFrameCount] = {};
    GPUFence graphicsQueueFence[kFrameCount];

    ID3D12DescriptorHeap* backbufferHeap = nullptr;
    ID3D12Resource* backbuffers[kFrameCount] = {};
    unsigned int rtvDescriptorSize = 0;

    ID3D12DescriptorHeap* dsvHeap = nullptr;
    ID3D12Resource* dsv = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle{};

    ID3D12RootSignature* rootSignature = nullptr;
    DescriptorHeap srvHeap;
    D3D12_VIEWPORT viewport{};
    D3D12_RECT scissorRect{};
    int width = 0, height = 0;

    ~Core() { shutdown(); }
    bool init(HWND hwnd, int _width, int _height);
    void shutdown();

    unsigned int frameIndex() const { return swapchain ? swapchain->GetCurrentBackBufferIndex() : 0; }
    ID3D12GraphicsCommandList4* getCommandList() const { return graphicsCommandList[frameIndex()]; }

    void resetCommandList();
    void runCommandList();
    void flushGraphicsQueue();
    void beginFrame(float r = 0, float g = 0, float b = 0, float a = 1);
    void bindBackbuffer(bool bindDepth = true);
    void beginRenderPass();
    void finishFrame();

    void uploadResource(ID3D12Resource* dst, const void* data, unsigned int size,
        D3D12_RESOURCE_STATES targetState, D3D12_PLACED_SUBRESOURCE_FOOTPRINT* footprint = NULL);
    ID3D12Resource* createBuffer(UINT64 byteSize, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES initialState) const;
    static std::string resolveAssetPath(const std::string& relativePath);

private:
    bool createRootSignature();
    bool isInitialized = false;
};
