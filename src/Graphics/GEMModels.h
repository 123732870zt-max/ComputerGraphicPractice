
#pragma once

#include "Core/Core.h"
#include "Core/Math.h"
#include "Graphics/Mesh.h"
#include "Graphics/Texture.h"
#include "Graphics/Shader.h"

#include <cctype>
#include <cfloat>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#pragma warning(push, 0)
#include "GEMLoader.h"
#pragma warning(pop)

inline std::string ResolveGEMTexture(
    const std::string& gemPath,
    const std::string& val)
{
    if (val.empty())
        return "";

    size_t sp = val.find_last_of("\\/");

    std::string base =
        (sp != std::string::npos)
        ? val.substr(sp + 1)
        : val;

    size_t dp = gemPath.find_last_of("\\/");

    std::string dir =
        (dp != std::string::npos)
        ? gemPath.substr(0, dp + 1)
        : "";

    if (std::ifstream(
        dir + "Textures/" + base,
        std::ios::binary).good())
    {
        return dir + "Textures/" + base;
    }

    if (std::ifstream(
        dir + base,
        std::ios::binary).good())
    {
        return dir + base;
    }

    return Core::resolveAssetPath(val);
}

// Load GEM materials
// 加载 GEM 材质
inline Material LoadGEMMaterial(
    Core* core,
    TextureManager& texs,
    const std::string& gemPath,
    GEMLoader::GEMMaterial& mat,
    std::string* outAlbPath = nullptr)
{
    std::string albP = ResolveGEMTexture(
        gemPath,
        mat.find("albedo").getValue());

    std::string nhP = ResolveGEMTexture(
        gemPath,
        mat.find("nh").getValue());

    std::string rmP = ResolveGEMTexture(
        gemPath,
        mat.find("rmax").getValue());

    if (outAlbPath)
        *outAlbPath = albP;

    Texture* alb = !albP.empty()
        ? texs.load(core, albP, albP, true)
        : nullptr;

    Texture* nh = !nhP.empty()
        ? texs.load(core, nhP, nhP, false)
        : nullptr;

    Texture* rm = !rmP.empty()
        ? texs.load(core, rmP, rmP, false)
        : nullptr;

    return (alb || nh || rm)
        ? texs.createMaterial(core, alb, nh, rm)
        : Material{};
}

struct GEMSubMesh
{
    std::unique_ptr<Mesh> mesh;

    Material material;

    bool isAlphaTested = false;
};

// Load static GEM meshes and identify foliage
// 加载静态 GEM 网格并识别枝叶
class StaticMesh
{
public:
    std::vector<GEMSubMesh> submeshes;

    Vec3 boundsMin, boundsMax;

    ~StaticMesh()
    {
        release();
    }

    bool load(
        Core* core,
        TextureManager& texs,
        const std::string& filename)
    {
        release();

        std::string resolved =
            Core::resolveAssetPath(filename);

        if (!std::ifstream(
            resolved, std::ios::binary).good())
            return false;

        GEMLoader::GEMModelLoader loader;

        std::vector<GEMLoader::GEMMesh> gms;

        loader.load(resolved, gms);

        boundsMin = {
            FLT_MAX, FLT_MAX, FLT_MAX
        };

        boundsMax = {
            -FLT_MAX, -FLT_MAX, -FLT_MAX
        };

        for (auto& gm : gms)
        {
            if (gm.verticesStatic.empty() ||
                gm.indices.empty())
                continue;

            std::vector<STATIC_VERTEX> verts(
                gm.verticesStatic.size());

            for (size_t j = 0;
                j < verts.size(); ++j)
            {
                std::memcpy(
                    &verts[j],
                    &gm.verticesStatic[j],
                    sizeof(STATIC_VERTEX));
            }

            GEMSubMesh sub;

            sub.mesh = std::make_unique<Mesh>();

            if (!sub.mesh->init(
                core, verts, gm.indices))
            {
                release();
                return false;
            }

            boundsMin = Vec3::Min(
                boundsMin,
                sub.mesh->boundsMin);

            boundsMax = Vec3::Max(
                boundsMax,
                sub.mesh->boundsMax);

            std::string albPath;

            sub.material = LoadGEMMaterial(
                core,
                texs,
                resolved,
                gm.material,
                &albPath);

            if (!sub.material.valid)
            {
                sub.material =
                    texs.createMaterial(core, nullptr);
            }

            for (char& c : albPath)
                c = (char)std::tolower((unsigned char)c);

            sub.isAlphaTested =
                albPath.find("branch") != std::string::npos ||
                albPath.find("leaf") != std::string::npos ||
                albPath.find("leaves") != std::string::npos ||
                albPath.find("foliage") != std::string::npos;

            submeshes.push_back(std::move(sub));
        }

        return !submeshes.empty();
    }

    void release()
    {
        submeshes.clear();
    }
};

// Load animated GEM meshes
// 加载动画 GEM 网格
#if __has_include("Graphics/Animation.h")

#include "Graphics/Animation.h"

class AnimatedMesh
{
public:
    std::vector<GEMSubMesh> submeshes;

    Animation animation;

    bool loadFromGEM(
        Core* core,
        TextureManager& texs,
        const std::string& filename)
    {
        release();

        std::string resolved =
            Core::resolveAssetPath(filename);

        if (!std::ifstream(
            resolved, std::ios::binary).good())
            return false;

        GEMLoader::GEMModelLoader loader;

        std::vector<GEMLoader::GEMMesh> gms;

        GEMLoader::GEMAnimation ga;

        loader.load(resolved, gms, ga);

        for (auto& gm : gms)
        {
            if (gm.verticesAnimated.empty() ||
                gm.indices.empty())
                continue;

            std::vector<ANIMATED_VERTEX> verts(
                gm.verticesAnimated.size());

            for (size_t j = 0;
                j < verts.size(); ++j)
            {
                std::memcpy(
                    &verts[j],
                    &gm.verticesAnimated[j],
                    sizeof(ANIMATED_VERTEX));
            }

            GEMSubMesh sub;

            sub.mesh = std::make_unique<Mesh>();

            if (!sub.mesh->init(
                core, verts, gm.indices))
            {
                release();
                return false;
            }

            sub.material = LoadGEMMaterial(
                core,
                texs,
                resolved,
                gm.material);

            submeshes.push_back(std::move(sub));
        }

        // Copy skeleton data and animation frames
        // 复制骨架数据与动画关键帧
        for (const auto& gb : ga.bones)
        {
            Bone b;

            b.name = gb.name;
            b.parentIndex = gb.parentIndex;

            std::memcpy(
                &b.offset,
                &gb.offset,
                16 * sizeof(float));

            animation.skeleton.bones.push_back(b);
        }

        std::memcpy(
            &animation.skeleton.globalInverse,
            &ga.globalInverse,
            16 * sizeof(float));

        for (const auto& clip : ga.animations)
        {
            AnimationSequence seq;

            seq.ticksPerSecond =
                clip.ticksPerSecond;

            seq.looping =
                (clip.name != "idle2" &&
                    clip.name != "roar" &&
                    clip.name != "death");

            for (const auto& gf : clip.frames)
            {
                AnimationFrame f;

                f.positions.resize(
                    gf.positions.size());

                f.rotations.resize(
                    gf.rotations.size());

                f.scales.resize(
                    gf.scales.size());

                for (size_t k = 0;
                    k < gf.positions.size(); ++k)
                {
                    std::memcpy(
                        &f.positions[k],
                        &gf.positions[k],
                        sizeof(Vec3));

                    std::memcpy(
                        &f.rotations[k],
                        &gf.rotations[k],
                        sizeof(Quaternion));

                    std::memcpy(
                        &f.scales[k],
                        &gf.scales[k],
                        sizeof(Vec3));
                }

                seq.frames.push_back(std::move(f));
            }

            animation.animations[clip.name] =
                std::move(seq);
        }

        return !submeshes.empty();
    }

    // Draw animated submeshes
    // 绘制动画子网格
    void draw(
        Core* core,
        ShaderManager& shaders,
        const std::string& sh,
        const Material* fallback = nullptr) const
    {
        for (const auto& sub : submeshes)
        {
            const Material* m =
                sub.material.valid
                ? &sub.material
                : fallback;

            if (m && m->valid)
            {
                shaders.updateTexturePS(
                    core,
                    sh,
                    "albedoTex",
                    m->heapOffset);
            }

            sub.mesh->draw(core);
        }
    }

    void release()
    {
        submeshes.clear();

        animation.skeleton.bones.clear();

        animation.animations.clear();
    }
};

#endif
