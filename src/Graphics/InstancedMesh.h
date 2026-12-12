// Instance data and buffer ownership
// 实例数据与缓冲区管理
#pragma once

#include "Core/Core.h"
#include "Core/Math.h"
#include "Graphics/Mesh.h"
#include "Game/Collision.h"
#include <cstring>
#include <vector>

struct INSTANCE
{
    Matrix w;
};

class InstanceBuffer
{
public:
    std::vector<Matrix> transforms;
    std::vector<AABB> worldBounds;
    std::vector<unsigned int> visibleIndices;

    ID3D12Resource* gpuBuffers[Core::kFrameCount] = {};
    INSTANCE* mapped[Core::kFrameCount] = {};

    D3D12_VERTEX_BUFFER_VIEW views[Core::kFrameCount] = {};

    ID3D12Resource* allGpuBuffer = nullptr;
    D3D12_VERTEX_BUFFER_VIEW allView{};

    unsigned int instanceCount = 0;
    unsigned int visibleCount = 0;

    InstanceBuffer() = default;

    ~InstanceBuffer()
    {
        release();
    }

    InstanceBuffer(const InstanceBuffer&) = delete;
    InstanceBuffer& operator=(const InstanceBuffer&) = delete;

    // Initialize instance buffers and world bounds
    // 初始化实例缓冲区和世界包围盒
    bool init(Core* core,
        const std::vector<Matrix>& mats,
        const AABB& localBox,
        float windPad = 0.35f)
    {
        release();

        if (!core || mats.empty())
            return false;

        transforms = mats;

        instanceCount = visibleCount =
            (unsigned int)mats.size();

        visibleIndices.reserve(mats.size());
        worldBounds.resize(mats.size());

        std::vector<INSTANCE> all(mats.size());

        for (size_t i = 0; i < mats.size(); ++i)
        {
            all[i].w = mats[i];

            AABB wb = AABB::transformByMatrix(
                localBox, mats[i]);

            wb.min -= Vec3(windPad, 0, windPad);

            wb.max += Vec3(
                windPad, 0.2f, windPad);

            worldBounds[i] = wb;
        }

        unsigned int bytes =
            (unsigned int)(sizeof(INSTANCE) * mats.size());

        allGpuBuffer = core->createBuffer(
            bytes,
            D3D12_HEAP_TYPE_DEFAULT,
            D3D12_RESOURCE_STATE_COMMON);

        if (!allGpuBuffer)
        {
            release();
            return false;
        }

        core->uploadResource(
            allGpuBuffer,
            all.data(),
            bytes,
            D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);

        allView = {
            allGpuBuffer->GetGPUVirtualAddress(),
            bytes,
            sizeof(INSTANCE)
        };

        for (unsigned int f = 0;
            f < Core::kFrameCount; ++f)
        {
            gpuBuffers[f] = core->createBuffer(
                bytes,
                D3D12_HEAP_TYPE_UPLOAD,
                D3D12_RESOURCE_STATE_GENERIC_READ);

            void* ptr = nullptr;

            D3D12_RANGE rr{ 0, 0 };

            if (!gpuBuffers[f] ||
                FAILED(gpuBuffers[f]->Map(0, &rr, &ptr)))
            {
                release();
                return false;
            }

            mapped[f] = static_cast<INSTANCE*>(ptr);

            std::memcpy(
                mapped[f],
                all.data(),
                bytes);

            views[f] = {
                gpuBuffers[f]->GetGPUVirtualAddress(),
                bytes,
                sizeof(INSTANCE)
            };
        }

        return true;
    }

    // Cull instances and update the visible buffer
    // 剔除实例并更新可见实例缓冲区
    unsigned int updateFrustumCulling(
        Core* core,
        const Frustum& frustum,
        bool enabled)
    {
        if (!core || transforms.empty())
            return 0;

        unsigned int f = core->frameIndex();
        unsigned int n = 0;

        visibleIndices.clear();

        for (unsigned int i = 0;
            i < instanceCount; ++i)
        {
            if (!enabled ||
                frustum.intersectsAABB(worldBounds[i]))
            {
                mapped[f][n++].w = transforms[i];

                visibleIndices.push_back(i);
            }
        }

        views[f].SizeInBytes = n * sizeof(INSTANCE);

        return (visibleCount = n);
    }

    // Draw instances and release GPU buffers
    // 绘制实例,释放 GPU 缓冲区
    void drawAllInstanced(
        Core* core,
        const Mesh& m) const
    {
        if (core && allGpuBuffer && instanceCount)
            m.drawInstanced(
                core, allView, instanceCount);
    }

    void drawInstanced(
        Core* core,
        const Mesh& m) const
    {
        if (core && visibleCount)
            m.drawInstanced(
                core,
                views[core->frameIndex()],
                visibleCount);
    }

    void release()
    {
        if (allGpuBuffer)
        {
            allGpuBuffer->Release();
            allGpuBuffer = nullptr;
        }

        for (unsigned int f = 0;
            f < Core::kFrameCount; ++f)
        {
            if (gpuBuffers[f])
            {
                if (mapped[f])
                {
                    gpuBuffers[f]->Unmap(0, nullptr);
                    mapped[f] = nullptr;
                }

                gpuBuffers[f]->Release();
                gpuBuffers[f] = nullptr;
            }
        }

        transforms.clear();
        worldBounds.clear();
        visibleIndices.clear();

        instanceCount = visibleCount = 0;
    }
};
