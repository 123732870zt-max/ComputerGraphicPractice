// Level prop data and world transform
// 关卡物体数据与世界变换
#pragma once

#include "Core/Core.h"
#include "Core/Math.h"
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct LevelPropDesc
{
    std::string shape, materialName, tag;

    Vec3 position, rotationDeg;
    Vec3 scale = Vec3(1, 1, 1);
    Vec3 tint = Vec3(1, 1, 1);

    float uvScale = 1.0f;
    float specPower = 24.0f;
    float specStrength = 0.35f;

    bool collide = true;

    Matrix buildWorldMatrix() const
    {
        return Matrix::translation(position)
            * Matrix::rotationY(rotationDeg.y * CGMath::DEG2RAD)
            * Matrix::rotationX(rotationDeg.x * CGMath::DEG2RAD)
            * Matrix::rotationZ(rotationDeg.z * CGMath::DEG2RAD)
            * Matrix::scaling(scale);
    }
};
// Static models, animated characters and grass

struct LevelStaticGemDesc
{
    std::string gemPath, tag;
    Vec3 position;

    float yawDeg = 0;
    float scale = 0.01f;

    bool collide = true;
};

struct LevelNPCDesc
{
    std::string modelKey = "trex", name;
    Vec3 position;

    float yawDeg = 180;
    float scale = 0.0052f;

    float detectRadius = 8.5f;
    float attackRadius = 3.8f;
    float interactRadius = 10.5f;
};

struct LevelGrassTuftDesc
{
    Vec3 position;
    float scale = 1.0f;
};
// Level settings, lighting and scene objects
// 关卡设置,光照,物体
struct LevelData
{
    std::string name = "Unnamed";
    std::string skyTextureMat = "sky_day";
    std::string forestFloorMat = "forest_floor";
    std::string courtyardMat = "courtyard_stone";
    std::string heroRelicMat = "relic_carved";
    std::string forestGemPath;

    Vec3 clearColor{ 0.11f, 0.24f, 0.44f };
    Vec3 skyZenith{ 0.12f, 0.32f, 0.66f };
    Vec3 skyHorizon{ 0.58f, 0.74f, 0.88f };

    Vec3 sunDir{ 0.72f, 0.56f, -0.40f };
    Vec3 sunColor{ 3.40f, 3.15f, 2.80f };
    Vec3 ambientSky{ 0.24f, 0.28f, 0.34f };
    Vec3 ambientGnd{ 0.06f, 0.055f, 0.05f };

    Vec3 pointLightBasePos{ 0, 2.9f, -1.2f };
    Vec3 pointLightColor{ 1, 0.62f, 0.28f };
    Vec3 playerSpawnPos{ 0, 0, -10.8f };
    Vec3 heroRelicPos{ 0, 2.05f, 0 };

    Vec3 waterPos{ -2.4f, 0.11f, -5.6f };

    float waterWidth = 4.0f;
    float waterDepth = 2.8f;

    float pointLightRadius = 13.0f;
    float pointLightIntensity = 1.45f;

    float arenaMinX = -30;
    float arenaMaxX = 30;
    float arenaMinZ = -30;
    float arenaMaxZ = 30;

    float playerSpawnYaw = 0;
    float playerSpawnPitch = -0.09f;

    float forestFloorHalfW = 38;
    float forestFloorHalfD = 38;
    float forestFloorUV = 18;

    float courtyardHalfW = 10.5f;
    float courtyardHalfD = 10.5f;
    float courtyardUV = 6.0f;

    float heroRelicScale = 0.95f;
    float heroRelicSpinSpeed = 0.75f;

    float forestGemBaseScale = 0.0085f;
    float forestMinXZ = -33;
    float forestMaxXZ = 33;
    float forestExcludeHalfXZ = 12.2f;
    float forestMinScale = 0.82f;
    float forestMaxScale = 1.38f;

    float grassBorderEdge = 10.3f;
    float grassOuterRange = 27.0f;

    int forestCount = 240;
    int grassBorderCount = 120;
    int grassOuterCount = 320;

    unsigned int forestSeed = 42;
    unsigned int grassSeed = 99;

    std::vector<LevelGrassTuftDesc> explicitTufts;
    std::vector<LevelPropDesc> props;
    std::vector<LevelStaticGemDesc> staticGems;
    std::vector<LevelNPCDesc> npcs;
};

// Read the level file
// 读取关卡文件
class LevelLoader
{
public:
    static bool loadFromFile(const std::string& path,
        LevelData& out,
        std::string* err = nullptr)
    {
        std::string resolved = Core::resolveAssetPath(path);

        std::ifstream f(resolved);

        if (!f.is_open())
        {
            if (err)
                *err = "Cannot open level: " + resolved;

            return false;
        }

        out = LevelData{};

        std::string line, cmd;
        bool headerOK = false;

        while (std::getline(f, line))
        {
            if (auto p = line.find('#'); p != std::string::npos)
                line = line.substr(0, p);

            std::istringstream iss(line);

            if (!(iss >> cmd))
                continue;

            if (!headerOK)
            {
                if (cmd != "CGL_LEVEL_V1")
                {
                    if (err)
                        *err = "Invalid header: " + cmd;

                    return false;
                }

                headerOK = true;
                continue;
            }

            if (cmd == "NAME")
                iss >> out.name;

            else if (cmd == "SKY_TEXTURE")
                iss >> out.skyTextureMat;

            else if (cmd == "CLEAR_COLOR")
                iss >> out.clearColor.x
                >> out.clearColor.y
                >> out.clearColor.z;

            else if (cmd == "SKY_ZENITH")
                iss >> out.skyZenith.x
                >> out.skyZenith.y
                >> out.skyZenith.z;

            else if (cmd == "SKY_HORIZON")
                iss >> out.skyHorizon.x
                >> out.skyHorizon.y
                >> out.skyHorizon.z;

            else if (cmd == "SUN_DIR")
            {
                Vec3 d;

                if (iss >> d.x >> d.y >> d.z)
                    out.sunDir = d.normalize();
            }

            else if (cmd == "SUN_COLOR")
                iss >> out.sunColor.x
                >> out.sunColor.y
                >> out.sunColor.z;

            else if (cmd == "AMBIENT_SKY")
                iss >> out.ambientSky.x
                >> out.ambientSky.y
                >> out.ambientSky.z;

            else if (cmd == "AMBIENT_GND")
                iss >> out.ambientGnd.x
                >> out.ambientGnd.y
                >> out.ambientGnd.z;

            else if (cmd == "POINT_LIGHT")
                iss >> out.pointLightBasePos.x
                >> out.pointLightBasePos.y
                >> out.pointLightBasePos.z
                >> out.pointLightColor.x
                >> out.pointLightColor.y
                >> out.pointLightColor.z
                >> out.pointLightRadius
                >> out.pointLightIntensity;

            else if (cmd == "ARENA_BOUNDS")
                iss >> out.arenaMinX
                >> out.arenaMaxX
                >> out.arenaMinZ
                >> out.arenaMaxZ;

            else if (cmd == "PLAYER_SPAWN")
                iss >> out.playerSpawnPos.x
                >> out.playerSpawnPos.y
                >> out.playerSpawnPos.z
                >> out.playerSpawnYaw
                >> out.playerSpawnPitch;

            else if (cmd == "FOREST_FLOOR")
                iss >> out.forestFloorHalfW
                >> out.forestFloorHalfD
                >> out.forestFloorUV
                >> out.forestFloorMat;

            else if (cmd == "COURTYARD")
                iss >> out.courtyardHalfW
                >> out.courtyardHalfD
                >> out.courtyardUV
                >> out.courtyardMat;

            else if (cmd == "HERO_RELIC")
                iss >> out.heroRelicPos.x
                >> out.heroRelicPos.y
                >> out.heroRelicPos.z
                >> out.heroRelicScale
                >> out.heroRelicMat
                >> out.heroRelicSpinSpeed;

            else if (cmd == "WATER")
                iss >> out.waterPos.x
                >> out.waterPos.y
                >> out.waterPos.z
                >> out.waterWidth
                >> out.waterDepth;

            else if (cmd == "FOREST_MODEL")
                iss >> out.forestGemPath
                >> out.forestGemBaseScale;

            else if (cmd == "INSTANCE_FOREST")
                iss >> out.forestCount
                >> out.forestSeed
                >> out.forestMinXZ
                >> out.forestMaxXZ
                >> out.forestExcludeHalfXZ
                >> out.forestMinScale
                >> out.forestMaxScale;

            else if (cmd == "GRASS_ZONE")
                iss >> out.grassBorderCount
                >> out.grassOuterCount
                >> out.grassSeed
                >> out.grassBorderEdge
                >> out.grassOuterRange;


            else if (cmd == "GRASS_TUFT")
            {
                LevelGrassTuftDesc g;

                if (iss >> g.position.x
                    >> g.position.y
                    >> g.position.z
                    >> g.scale)
                {
                    out.explicitTufts.push_back(g);
                }
                }

            else if (cmd == "PROP")
            {
                LevelPropDesc p;
                int c = 1;

                if (iss >> p.shape
                    >> p.position.x
                    >> p.position.y
                    >> p.position.z
                    >> p.rotationDeg.x
                    >> p.rotationDeg.y
                    >> p.rotationDeg.z
                    >> p.scale.x
                    >> p.scale.y
                    >> p.scale.z
                    >> p.materialName
                    >> p.uvScale
                    >> p.specPower
                    >> p.specStrength
                    >> p.tint.x
                    >> p.tint.y
                    >> p.tint.z
                    >> c
                    >> p.tag)
                {
                    p.collide = (c != 0);
                    out.props.push_back(p);
                }
                }

            else if (cmd == "STATIC_GEM")
            {
                LevelStaticGemDesc g;
                int c = 1;

                if (iss >> g.gemPath
                    >> g.position.x
                    >> g.position.y
                    >> g.position.z
                    >> g.yawDeg
                    >> g.scale
                    >> c
                    >> g.tag)
                {
                    g.collide = (c != 0);
                    out.staticGems.push_back(g);
                }
                }

            else if (cmd == "NPC_GEM")
            {
                LevelNPCDesc n;

                if (iss >> n.modelKey
                    >> n.position.x
                    >> n.position.y
                    >> n.position.z
                    >> n.yawDeg
                    >> n.scale
                    >> n.detectRadius
                    >> n.attackRadius
                    >> n.interactRadius
                    >> n.name)
                {
                    out.npcs.push_back(n);
                }
                }
        }

        return headerOK;
    }
};