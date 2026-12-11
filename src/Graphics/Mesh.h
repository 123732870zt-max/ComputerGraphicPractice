#pragma once

// Static and animated vertex structs that match GEM layout 
// 静态与骨骼蒙皮顶点结构体
#include "Core/Core.h"
#include "Core/Math.h"
#include <cfloat>
#include <vector>

struct STATIC_VERTEX
{
    Vec3 pos, normal;
    Vec4 tangent;
    float tu = 0.0f, tv = 0.0f;
};

struct ANIMATED_VERTEX
{
    Vec3 pos, normal;
    Vec4 tangent;
    float tu = 0.0f, tv = 0.0f;
    unsigned int bonesIDs[4] = { 0, 0, 0, 0 };
    float boneWeights[4] = { 0, 0, 0, 0 };
};

// Input layouts for static, instanced, and animated meshes 
// 静态、实例化与骨骼动画输入布局缓存
class VertexLayoutCache
{
public:
    static const D3D12_INPUT_LAYOUT_DESC& getStaticLayout()
    {
        static const D3D12_INPUT_ELEMENT_DESC l[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TANGENT",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };
        static const D3D12_INPUT_LAYOUT_DESC d = { l, _countof(l) };
        return d;
    }

    static const D3D12_INPUT_LAYOUT_DESC& getStaticInstancedLayout()
    {
        static const D3D12_INPUT_ELEMENT_DESC l[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,   0 },
            { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,   0 },
            { "TANGENT",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,   0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,   0 },
            { "WORLD",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0,                            D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
            { "WORLD",    1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16,                           D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
            { "WORLD",    2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32,                           D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
            { "WORLD",    3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48,                           D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
        };
        static const D3D12_INPUT_LAYOUT_DESC d = { l, _countof(l) };
        return d;
    }

    static const D3D12_INPUT_LAYOUT_DESC& getAnimatedLayout()
    {
        static const D3D12_INPUT_ELEMENT_DESC l[] = {
            { "POSITION",    0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "NORMAL",      0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TANGENT",     0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD",    0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "BONEIDS",     0, DXGI_FORMAT_R32G32B32A32_UINT,  0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "BONEWEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };
        static const D3D12_INPUT_LAYOUT_DESC d = { l, _countof(l) };
        return d;
    }
};

// GPU mesh buffers
// 显存网格缓冲

class Mesh
{
public:
    ID3D12Resource* vertexBuffer = nullptr, * indexBuffer = nullptr;
    D3D12_VERTEX_BUFFER_VIEW vbView{};
    D3D12_INDEX_BUFFER_VIEW ibView{};
    unsigned int numMeshIndices = 0;
    Vec3 boundsMin, boundsMax;

    Mesh() = default;
    ~Mesh() { release(); }
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    bool init(Core* core, const void* verts, size_t stride, size_t nVerts, const unsigned int* inds, size_t nInds)
    {
        release();
        if (!core || !verts || !inds || !nVerts || !nInds) return false;
        unsigned int vbSz = (unsigned int)(stride * nVerts), ibSz = (unsigned int)(sizeof(unsigned int) * nInds);
        vertexBuffer = core->createBuffer(vbSz, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
        indexBuffer = core->createBuffer(ibSz, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
        if (!vertexBuffer || !indexBuffer) { release(); return false; }
        core->uploadResource(vertexBuffer, verts, vbSz, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        core->uploadResource(indexBuffer, inds, ibSz, D3D12_RESOURCE_STATE_INDEX_BUFFER);
        vbView = { vertexBuffer->GetGPUVirtualAddress(), vbSz, (UINT)stride };
        ibView = { indexBuffer->GetGPUVirtualAddress(), ibSz, DXGI_FORMAT_R32_UINT };
        numMeshIndices = (unsigned int)nInds;
        return true;
    }

    bool init(Core* core, const std::vector<STATIC_VERTEX>& verts, const std::vector<unsigned int>& inds)
    {
        boundsMin = { FLT_MAX, FLT_MAX, FLT_MAX }; boundsMax = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        for (const auto& v : verts) { boundsMin = Vec3::Min(boundsMin, v.pos); boundsMax = Vec3::Max(boundsMax, v.pos); }
        return init(core, verts.data(), sizeof(STATIC_VERTEX), verts.size(), inds.data(), inds.size());
    }

    bool init(Core* core, const std::vector<ANIMATED_VERTEX>& verts, const std::vector<unsigned int>& inds)
    {
        return init(core, verts.data(), sizeof(ANIMATED_VERTEX), verts.size(), inds.data(), inds.size());
    }

    void draw(Core* core) const
    {
        auto* cmd = core->getCommandList();
        cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd->IASetVertexBuffers(0, 1, &vbView);
        cmd->IASetIndexBuffer(&ibView);
        cmd->DrawIndexedInstanced(numMeshIndices, 1, 0, 0, 0);
    }

    void drawInstanced(Core* core, const D3D12_VERTEX_BUFFER_VIEW& instView, unsigned int count) const
    {
        auto* cmd = core->getCommandList();
        D3D12_VERTEX_BUFFER_VIEW views[2] = { vbView, instView };
        cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd->IASetVertexBuffers(0, 2, views);
        cmd->IASetIndexBuffer(&ibView);
        cmd->DrawIndexedInstanced(numMeshIndices, count, 0, 0, 0);
    }

    void release()
    {
        if (vertexBuffer) { vertexBuffer->Release(); vertexBuffer = nullptr; }
        if (indexBuffer) { indexBuffer->Release();  indexBuffer = nullptr; }
        numMeshIndices = 0;
    }
};