#pragma once

#include "Core/Core.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct ConstantBufferVariable { unsigned int offset = 0, size = 0; };

// 256-byte aligned constant buffer ring buffer 
// 256 字节对齐环形常量缓冲与影子数据
class ConstantBuffer
{
public:
    std::string name;
    unsigned int bindPoint = 0, cbSizeInBytes = 0, maxDrawCalls = 0, offsetIndex = 0;
    std::map<std::string, ConstantBufferVariable> constantBufferData;
    ID3D12Resource* constantBuffer = nullptr;
    unsigned char* buffer = nullptr;
    std::vector<unsigned char> stagingData;

    ConstantBuffer() = default;
    ~ConstantBuffer() { release(); }
    ConstantBuffer(const ConstantBuffer&) = delete;
    ConstantBuffer& operator=(const ConstantBuffer&) = delete;

    bool init(Core* core, unsigned int sizeInBytes, unsigned int _maxDrawCalls = 1024)
    {
        release();
        cbSizeInBytes = std::max(256u, (sizeInBytes + 255u) & ~255u);
        maxDrawCalls = (cbSizeInBytes > 4096u && _maxDrawCalls > 64u) ? 64u : _maxDrawCalls;
        offsetIndex = 0;
        stagingData.assign(cbSizeInBytes, 0);
        constantBuffer = core->createBuffer((UINT64)cbSizeInBytes * maxDrawCalls, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        if (!constantBuffer || FAILED(constantBuffer->Map(0, NULL, reinterpret_cast<void**>(&buffer)))) { release(); return false; }
        return true;
    }

    bool update(const std::string& varName, const void* data)
    {
        auto it = constantBufferData.find(varName);
        if (it == constantBufferData.end() || !data || it->second.offset + it->second.size > stagingData.size()) return false;
        std::memcpy(stagingData.data() + it->second.offset, data, it->second.size);
        return true;
    }

    D3D12_GPU_VIRTUAL_ADDRESS getGPUAddress()
    {
        unsigned int off = offsetIndex * cbSizeInBytes;
        std::memcpy(buffer + off, stagingData.data(), stagingData.size());
        return constantBuffer->GetGPUVirtualAddress() + off;
    }

    void next() { if (++offsetIndex >= maxDrawCalls) offsetIndex = 0; }

    void release()
    {
        if (constantBuffer) { if (buffer) { constantBuffer->Unmap(0, NULL); buffer = nullptr; } constantBuffer->Release(); constantBuffer = nullptr; }
        stagingData.clear(); cbSizeInBytes = maxDrawCalls = offsetIndex = 0;
    }
};