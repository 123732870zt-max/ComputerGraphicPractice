#pragma once

// Headers and procedural Plane ground mesh
// 头文件与程序化地面网格

#include "Graphics/Mesh.h"
#include "Graphics/Shader.h"
#include "Game/Collision.h"
#include <cmath>
#include <vector>

class Plane
{
public:
    Mesh mesh;
    bool init(Core* core, float hw = 15.0f, float hd = 15.0f, float uv = 6.0f)
    {
        const Vec3 n(0, 1, 0); const Vec4 t(1, 0, 0, 1);
        std::vector<STATIC_VERTEX> v = {
            {{-hw, 0, -hd}, n, t, 0, uv}, {{-hw, 0, hd}, n, t, 0, 0},
            {{ hw, 0,  hd}, n, t, uv, 0}, {{ hw, 0, -hd}, n, t, uv, uv},
        };
        return mesh.init(core, v, { 0, 1, 2, 0, 2, 3 });
    }
    void release() { mesh.release(); }
};

// Procedural Cube and parametric Sphere meshes
// 立方体与经纬度球体网格

class Cube
{
public:
    Mesh mesh;
    bool init(Core* core, float h = 1.0f)
    {
        const Vec3 p[8] = { {-h,-h,-h},{h,-h,-h},{h,h,-h},{-h,h,-h}, {-h,-h,h},{h,-h,h},{h,h,h},{-h,h,h} };
        std::vector<STATIC_VERTEX> v; std::vector<unsigned int> idx;
        auto face = [&](int a, int b, int c, int d, Vec3 n, Vec3 t) {
            unsigned int k = (unsigned int)v.size(); Vec4 t4(t, 1.0f);
            v.push_back({ p[a], n, t4, 0, 1 }); v.push_back({ p[b], n, t4, 1, 1 });
            v.push_back({ p[c], n, t4, 1, 0 }); v.push_back({ p[d], n, t4, 0, 0 });
            idx.insert(idx.end(), { k, k + 3, k + 2, k, k + 2, k + 1 });
            };
        face(0, 1, 2, 3, { 0,0,-1 }, { 1,0,0 });  face(5, 4, 7, 6, { 0,0,1 }, { -1,0,0 });
        face(4, 0, 3, 7, { -1,0,0 }, { 0,0,-1 }); face(1, 5, 6, 2, { 1,0,0 }, { 0,0,1 });
        face(3, 2, 6, 7, { 0,1,0 }, { 1,0,0 });  face(4, 5, 1, 0, { 0,-1,0 }, { 1,0,0 });
        return mesh.init(core, v, idx);
    }
    void release() { mesh.release(); }
};

class Sphere
{
public:
    Mesh mesh;
    bool init(Core* core, int rings = 24, int segs = 32, float r = 1.0f)
    {
        std::vector<STATIC_VERTEX> v; std::vector<unsigned int> idx;
        for (int lat = 0; lat <= rings; ++lat)
        {
            float th = (float)lat * CGMath::PI / (float)rings, st = std::sin(th), ct = std::cos(th);
            for (int lon = 0; lon <= segs; ++lon)
            {
                float ph = (float)lon * CGMath::TWO_PI / (float)segs, sp = std::sin(ph), cp = std::cos(ph);
                Vec3 n(st * cp, ct, st * sp);
                v.push_back({ n * r, n.normalize(), Vec4(-sp, 0, cp, 1), (float)lon / segs, (float)lat / rings });
            }
        }
        for (int lat = 0; lat < rings; ++lat)
            for (int lon = 0; lon < segs; ++lon)
            {
                unsigned int c = (unsigned int)(lat * (segs + 1) + lon), nx = c + (unsigned int)(segs + 1);
                idx.insert(idx.end(), { c, c + 1, nx, c + 1, nx + 1, nx });
            }
        return mesh.init(core, v, idx);
    }
    void draw(Core* core) const { mesh.draw(core); }
    void release() { mesh.release(); }
};

// GrassTuft foliage mesh 
// 镂空草丛网格
class GrassTuft
{
public:
    Mesh mesh;
    bool init(Core* core, float w = 1.15f, float h = 0.90f)
    {
        std::vector<STATIC_VERTEX> v; std::vector<unsigned int> idx;
        float hw = w * 0.5f;
        for (int i = 0; i < 3; ++i)
        {
            float a = i * CGMath::PI / 3.0f, c = std::cos(a), s = std::sin(a);
            Vec3 r(c, 0, s), nr = (Vec3(0, 1, 0) + Vec3(-s, 0, c) * 0.25f).normalize(), nt(0, 1, 0);
            Vec4 t4(r, 1.0f);
            unsigned int k = (unsigned int)v.size();
            v.push_back({ r * (-hw), nr, t4, 0, 1 }); v.push_back({ r * hw, nr, t4, 1, 1 });
            v.push_back({ r * hw + Vec3(0,h,0), nt, t4, 1, 0 }); v.push_back({ r * (-hw) + Vec3(0,h,0), nt, t4, 0, 0 });
            idx.insert(idx.end(), { k, k + 3, k + 2, k, k + 2, k + 1 });
        }
        return mesh.init(core, v, idx);
    }
    void release() { mesh.release(); }
};

// Twelve-edge DebugWireframeBox for F1 visualization 
// 十二棱调试线框盒

class DebugWireframeBox
{
public:
    ID3D12Resource* vb = nullptr, * ib = nullptr;
    D3D12_VERTEX_BUFFER_VIEW vbView{};
    D3D12_INDEX_BUFFER_VIEW ibView{};
    ~DebugWireframeBox() { release(); }

    static const D3D12_INPUT_LAYOUT_DESC& getInputLayout()
    {
        static const D3D12_INPUT_ELEMENT_DESC l[] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 } };
        static const D3D12_INPUT_LAYOUT_DESC d = { l, 1 };
        return d;
    }

    bool init(Core* core)
    {
        release();
        const Vec3 v[8] = { {-0.5f,-0.5f,-0.5f},{0.5f,-0.5f,-0.5f},{0.5f,0.5f,-0.5f},{-0.5f,0.5f,-0.5f},
                            {-0.5f,-0.5f, 0.5f},{0.5f,-0.5f, 0.5f},{0.5f,0.5f, 0.5f},{-0.5f,0.5f, 0.5f} };
        const unsigned int idx[24] = { 0,1,1,2,2,3,3,0, 4,5,5,6,6,7,7,4, 0,4,1,5,2,6,3,7 };
        vb = core->createBuffer(sizeof(v), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
        ib = core->createBuffer(sizeof(idx), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
        if (!vb || !ib) { release(); return false; }
        core->uploadResource(vb, v, sizeof(v), D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        core->uploadResource(ib, idx, sizeof(idx), D3D12_RESOURCE_STATE_INDEX_BUFFER);
        vbView = { vb->GetGPUVirtualAddress(), sizeof(v), sizeof(Vec3) };
        ibView = { ib->GetGPUVirtualAddress(), sizeof(idx), DXGI_FORMAT_R32_UINT };
        return true;
    }

    void drawBox(Core* core, ShaderManager& shaders, const AABB& box, const Matrix& vp, const Vec4& color) const
    {
        Matrix w = Matrix::translation(box.center()) * Matrix::scaling(box.size() + Vec3(0.008f, 0.008f, 0.008f));
        shaders.updateConstantVS("DebugLine", "lineVSBuffer", "W", &w);
        shaders.updateConstantVS("DebugLine", "lineVSBuffer", "VP", &vp);
        shaders.updateConstantPS("DebugLine", "linePSBuffer", "lineColor", &color);
        shaders.apply(core, "DebugLine");
        auto* cmd = core->getCommandList();
        cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
        cmd->IASetVertexBuffers(0, 1, &vbView);
        cmd->IASetIndexBuffer(&ibView);
        cmd->DrawIndexedInstanced(24, 1, 0, 0, 0);
    }

    void release() { if (vb) { vb->Release(); vb = nullptr; } if (ib) { ib->Release(); ib = nullptr; } }
};