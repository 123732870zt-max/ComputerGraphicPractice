#pragma once

#include "Core/Core.h"
#include "Core/Math.h"
#include "Graphics/Mesh.h"
#include "Graphics/Primitives.h"
#include "Graphics/Shader.h"
#include "Graphics/PSO.h"
#include "Graphics/Texture.h"

#include <cmath>
#include <random>
#include <vector>


class Skybox
{
public:
    Sphere dome;

    bool init(Core* core)
    {
        return dome.init(core, 20, 32, 1.0f);
    }

    void draw(
        Core* core,
        PSOManager& psos,
        ShaderManager& shaders,
        const Matrix& view,
        const Matrix& proj,
        const Material& skyMat) const
    {
        Matrix v = view;

        v.a[0][3] = v.a[1][3] = v.a[2][3] = 0.0f;

        Matrix vpNoTrans = proj * v;

        psos.bind(core, "Skybox");

        shaders.updateConstantVS(
            "Skybox", "skyboxVSBuffer",
            "VP_NoTrans", &vpNoTrans);

        shaders.updateTexturePS(
            core, "Skybox", "skyTex",
            skyMat.heapOffset);

        shaders.apply(core, "Skybox");

        dome.draw(core);
    }

    void release()
    {
        dome.release();
    }
};
// Water surface grid
// 水面网格
class WaterSurface
{
public:
    Mesh mesh;

    Vec3 center = Vec3(-2.4f, 0.11f, -5.6f);

    bool init(
        Core* core,
        int gx = 48,
        int gz = 36,
        float w = 4.0f,
        float d = 2.8f,
        const Vec3& pos = Vec3(-2.4f, 0.11f, -5.6f))
    {
        center = pos;

        std::vector<STATIC_VERTEX> v;
        std::vector<unsigned int> idx;

        for (int z = 0; z <= gz; ++z)
        {
            for (int x = 0; x <= gx; ++x)
            {
                float u = (float)x / gx;
                float vv = (float)z / gz;

                v.push_back({
                    { (u - 0.5f) * w, 0.0f, (vv - 0.5f) * d },
                    { 0, 1, 0 },
                    { 1, 0, 0, 1 },
                    u, vv
                    });
            }
        }

        unsigned int stride = (unsigned int)(gx + 1);

        for (int z = 0; z < gz; ++z)
        {
            for (int x = 0; x < gx; ++x)
            {
                unsigned int i0 = (unsigned int)z * stride + x;
                unsigned int i2 = i0 + stride;

                idx.insert(idx.end(), {
                    i0, i2, i0 + 1,
                    i0 + 1, i2, i2 + 1
                    });
            }
        }

        return mesh.init(core, v, idx);
    }

    void draw(
        Core* core,
        PSOManager& psos,
        ShaderManager& shaders,
        const Matrix& vp,
        const Vec3& camPos,
        const Vec3& sunDir,
        const Vec3& sunCol,
        const Vec3& zenith,
        const Vec3& horizon,
        const Material& nrmMat,
        float t) const
    {
        Matrix w = Matrix::translation(center);

        Vec4 wp(t, 1, 0, 0);
        Vec4 cp(camPos, t);
        Vec4 sd(sunDir, 1);
        Vec4 sc(sunCol, 1);
        Vec4 sz(zenith, 1);
        Vec4 sh(horizon, 1);

        psos.bind(core, "Water");

        shaders.updateTexturePS(
            core, "Water", "waterNormalTex",
            nrmMat.heapOffset);

        shaders.updateConstantVS(
            "Water", "waterVSBuffer", "W", &w);

        shaders.updateConstantVS(
            "Water", "waterVSBuffer", "VP", &vp);

        shaders.updateConstantVS(
            "Water", "waterVSBuffer", "waveParams", &wp);

        shaders.updateConstantPS(
            "Water", "waterPSBuffer", "cameraPos", &cp);

        shaders.updateConstantPS(
            "Water", "waterPSBuffer", "sunDir", &sd);

        shaders.updateConstantPS(
            "Water", "waterPSBuffer", "sunColor", &sc);

        shaders.updateConstantPS(
            "Water", "waterPSBuffer", "skyZenith", &sz);

        shaders.updateConstantPS(
            "Water", "waterPSBuffer", "skyHorizon", &sh);

        shaders.apply(core, "Water");

        mesh.draw(core);
    }

    void release()
    {
        mesh.release();
    }
};


// Particle properties
// 粒子属性

struct ParticleVertex
{
    Vec3 center;
    float size;
    Vec4 color;
    float ox, oy, u, v;
};

struct Particle
{
    Vec3 pos, vel;

    float age = 0;
    float life = 2;
    float size = 0.28f;
    float mass = 1;
};

class ParticleSystem
{
public:
    static constexpr unsigned int kMax = 64;

    std::vector<Particle> particles;

    Vec3 origin = Vec3(0, 2.05f, 0);
    Vec3 tint = Vec3(1, 0.68f, 0.30f);

    ID3D12Resource* vbs[Core::kFrameCount] = {};

    ParticleVertex* mapped[Core::kFrameCount] = {};

    D3D12_VERTEX_BUFFER_VIEW vbViews[Core::kFrameCount] = {};

    ID3D12Resource* ib = nullptr;

    D3D12_INDEX_BUFFER_VIEW ibView{};

    std::mt19937 rng{ 1337 };

    ~ParticleSystem()
    {
        release();
    }

    static const D3D12_INPUT_LAYOUT_DESC& getInputLayout()
    {
        static const D3D12_INPUT_ELEMENT_DESC l[] =
        {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,
                0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },

            { "PSIZE", 0, DXGI_FORMAT_R32_FLOAT,
                0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },

            { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT,
                0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },

            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,
                0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },

            { "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT,
                0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };

        static const D3D12_INPUT_LAYOUT_DESC d =
        {
            l, _countof(l)
        };

        return d;
    }

    // Initialise particle buffers
    // 初始化粒子缓冲区
    bool init(Core* core)
    {
        release();

        particles.resize(kMax);

        for (auto& p : particles)
            respawn(p, true);

        unsigned int vbBytes =
            kMax * 4 * (unsigned int)sizeof(ParticleVertex);

        for (unsigned int f = 0; f < Core::kFrameCount; ++f)
        {
            vbs[f] = core->createBuffer(
                vbBytes,
                D3D12_HEAP_TYPE_UPLOAD,
                D3D12_RESOURCE_STATE_GENERIC_READ);

            void* ptr = nullptr;

            D3D12_RANGE rr{ 0, 0 };

            if (!vbs[f] || FAILED(vbs[f]->Map(0, &rr, &ptr)))
            {
                release();
                return false;
            }

            mapped[f] = static_cast<ParticleVertex*>(ptr);

            vbViews[f] =
            {
                vbs[f]->GetGPUVirtualAddress(),
                vbBytes,
                sizeof(ParticleVertex)
            };
        }

        std::vector<unsigned int> idx;

        for (unsigned int i = 0; i < kMax; ++i)
        {
            unsigned int b = i * 4;

            idx.insert(idx.end(), {
                b, b + 1, b + 2,
                b, b + 2, b + 3
                });
        }

        unsigned int ibBytes =
            (unsigned int)(idx.size() * sizeof(unsigned int));

        ib = core->createBuffer(
            ibBytes,
            D3D12_HEAP_TYPE_DEFAULT,
            D3D12_RESOURCE_STATE_COMMON);

        if (!ib)
        {
            release();
            return false;
        }

        core->uploadResource(
            ib,
            idx.data(),
            ibBytes,
            D3D12_RESOURCE_STATE_INDEX_BUFFER);

        ibView =
        {
            ib->GetGPUVirtualAddress(),
            ibBytes,
            DXGI_FORMAT_R32_UINT
        };

        return true;
    }

    void configure(const Vec3& o, const Vec3& c)
    {
        origin = o;
        tint = c;

        for (auto& p : particles)
            respawn(p, true);
    }


    // Update particle motion
    // 更新粒子运动


    void update(Core* core, float dt, float t)
    {
        const Vec3 wind(
            0.28f * std::sin(t * 0.7f),
            0.72f,
            0.20f * std::cos(t * 0.5f));

        ParticleVertex* dst = mapped[core->frameIndex()];

        static const float ox[4] =
        {
            -0.5f, 0.5f, 0.5f, -0.5f
        };

        static const float oy[4] =
        {
            -0.5f, -0.5f, 0.5f, 0.5f
        };

        static const float u[4] = { 0, 1, 1, 0 };
        static const float v[4] = { 1, 1, 0, 0 };

        for (unsigned int i = 0; i < kMax; ++i)
        {
            Particle& p = particles[i];

            if ((p.age += dt) >= p.life)
                respawn(p, false);

            Vec3 toAxis(
                origin.x - p.pos.x,
                0.0f,
                origin.z - p.pos.z);

            Vec3 swirl(
                -toAxis.z,
                0.0f,
                toAxis.x);

            Vec3 force =
                wind +
                toAxis * 0.55f +
                swirl * 0.85f -
                p.vel * 0.65f;

            p.vel += (force / p.mass) * dt;

            p.pos += p.vel * dt;

            float lt = CGMath::Clamp(
                p.age / p.life, 0.0f, 1.0f);

            float sz =
                p.size * (0.75f + 0.65f * (1.0f - lt));

            Vec4 col(
                tint * 1.35f,
                std::sin(lt * CGMath::PI) * 0.88f);

            for (int c = 0; c < 4; ++c)
            {
                dst[i * 4 + c] =
                {
                    p.pos, sz, col,
                    ox[c], oy[c], u[c], v[c]
                };
            }
        }
    }


    void draw(
        Core* core,
        PSOManager& psos,
        ShaderManager& shaders,
        const Matrix& vp,
        const Vec3& camPos,
        const Material& mat) const
    {
        Vec4 cp(camPos, 1);
        Vec4 up(0, 1, 0, 0);

        psos.bind(core, "Particles");

        shaders.updateTexturePS(
            core, "Particles", "spriteTex",
            mat.heapOffset);

        shaders.updateConstantVS(
            "Particles", "particleVSBuffer",
            "VP", &vp);

        shaders.updateConstantVS(
            "Particles", "particleVSBuffer",
            "camPos", &cp);

        shaders.updateConstantVS(
            "Particles", "particleVSBuffer",
            "camUp", &up);

        shaders.apply(core, "Particles");

        auto* cmd = core->getCommandList();

        cmd->IASetPrimitiveTopology(
            D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        cmd->IASetVertexBuffers(
            0, 1, &vbViews[core->frameIndex()]);

        cmd->IASetIndexBuffer(&ibView);

        cmd->DrawIndexedInstanced(
            kMax * 6, 1, 0, 0, 0);
    }

    // Release buffers
    // 释放缓冲区
    void release()
    {
        for (unsigned int f = 0; f < Core::kFrameCount; ++f)
        {
            if (vbs[f])
            {
                if (mapped[f])
                {
                    vbs[f]->Unmap(0, nullptr);
                    mapped[f] = nullptr;
                }

                vbs[f]->Release();
                vbs[f] = nullptr;
            }
        }

        if (ib)
        {
            ib->Release();
            ib = nullptr;
        }

        particles.clear();
    }

private:
    void respawn(Particle& p, bool randAge)
    {
        std::uniform_real_distribution<float> u(0.0f, 1.0f);

        float a = u(rng) * CGMath::TWO_PI;
        float r = 0.35f + u(rng) * 1.0f;

        p.pos = origin + Vec3(
            std::cos(a) * r,
            (u(rng) - 0.5f) * 0.6f,
            std::sin(a) * r);

        p.vel = Vec3(
            -std::sin(a) * 0.45f,
            0.35f + u(rng) * 0.45f,
            std::cos(a) * 0.45f);

        p.life = 1.8f + u(rng) * 1.8f;

        p.age = randAge ? u(rng) * p.life : 0.0f;

        p.size = 0.22f + u(rng) * 0.22f;

        p.mass = 0.8f + u(rng) * 0.5f;
    }
};
