
#include "Core/Window.h"
#include "Core/Core.h"
#include "Core/Timer.h"
#include "Core/Math.h"
#include "Graphics/Shader.h"
#include "Graphics/PSO.h"
#include "Graphics/Primitives.h"
#include "Game/Camera.h"
#include "Graphics/Texture.h"
#include <cmath>
#include <string>
#include <unordered_map>
#include "Game/Level.h"
#include <vector>
#include "Graphics/InstancedMesh.h"
#include "Graphics/GEMModels.h"
#include "Game/NPCController.h"
#include <memory>
#include <random>
#include "Effects/Effects.h"
#include "Graphics/RenderTargets.h"
#include <cstdio>

struct RuntimeGem
{
    StaticMesh* model;
    Matrix world;
    AABB box;
};

struct RuntimeProp
{
    bool isSphere;
    Matrix world;
    AABB box;
    Vec4 col;
    std::string mat;
    float uv, spec;
};
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    const int width = 1280;
    const int height = 720;

    Window win;
    if (!win.create(width, height, "ComputerGraphicGameProject - DX12"))
        return 1;
    // Initialize DX12 and the frame timer
    // 初始化 DX12 和帧计时器
    Core core;
    if (!core.init(win.hwnd, width, height))
        return 1;

    Timer timer;

    // Create the opaque lighting pipeline
    // 创建不透明光照管线
    ShaderManager shaders;
    PSOManager psos;
    const D3D12_INPUT_LAYOUT_DESC kNoLayout = { NULL, 0 };

    std::string shaderErr;
    if (!shaders.load(&core, "LitNormal", "shaders/StaticVS.hlsl",
        "shaders/LitNormalPS.hlsl", &shaderErr))
    {
        MessageBoxA(win.hwnd, shaderErr.c_str(), "Shader Error", MB_OK);
        return 2;
    }

    Shader* lit = shaders.get("LitNormal");

    if (!psos.createPSO(&core, "OpaqueLitNormal", lit->vs, lit->ps,
        VertexLayoutCache::getStaticLayout(), PSOMode::Opaque))
        return 3;

    // Create static and instanced mesh pipelines
    // 创建静态与实例化网格管线

    const struct
    {
        const char* name, * vs, * ps;
    } kShaders[] = {
        // Shadow and post-processing shaders

        { "ShadowStatic", "shaders/StaticVS.hlsl", "" },

        { "ShadowInstanced", "shaders/InstancedVS.hlsl", "" },

        { "ShadowInstancedAlpha", "shaders/InstancedVS.hlsl",
          "shaders/ShadowAlphaTestPS.hlsl" },

        { "ShadowSkinned", "shaders/SkinnedVS.hlsl", "" },

        { "PostProcess", "shaders/FullscreenVS.hlsl",
          "shaders/PostProcessPS.hlsl" },
        {
            "Water",
            "shaders/WaterVS.hlsl",
            "shaders/WaterPS.hlsl"
        },
        {
            "Particles",
            "shaders/ParticleVS.hlsl",
            "shaders/ParticlePS.hlsl"
        },
        {
            "Skybox",
            "shaders/SkyboxVS.hlsl",
            "shaders/SkyboxPS.hlsl"
        },

        {
            "SkinnedLit",
            "shaders/SkinnedVS.hlsl",
            "shaders/LitNormalPS.hlsl"
        },
        {
            "LitNormalAlphaTest",
            "shaders/StaticVS.hlsl",
            "shaders/LitNormalAlphaTestPS.hlsl"
        },
        {
            "InstancedLit",
            "shaders/InstancedVS.hlsl",
            "shaders/LitNormalPS.hlsl"
        },
        {
            "InstancedAlphaTest",
            "shaders/InstancedVS.hlsl",
            "shaders/LitNormalAlphaTestPS.hlsl"
        }
    };

    for (const auto& s : kShaders)
    {
        if (!shaders.load(
            &core, s.name, s.vs, s.ps, &shaderErr))
        {
            MessageBoxA(
                win.hwnd,
                shaderErr.c_str(),
                "Shader Error",
                MB_OK | MB_ICONERROR);

            return 2;
        }
    }

    const struct
    {
        const char* pso, * sh;
        D3D12_INPUT_LAYOUT_DESC lay;
        PSOMode mode;
    } kPSOs[] = {
        { "ShadowStatic", "ShadowStatic",
          VertexLayoutCache::getStaticLayout(),
          PSOMode::ShadowOpaque },

        { "ShadowInstanced", "ShadowInstanced",
          VertexLayoutCache::getStaticInstancedLayout(),
          PSOMode::ShadowOpaque },

        { "ShadowInstancedAlpha", "ShadowInstancedAlpha",
          VertexLayoutCache::getStaticInstancedLayout(),
          PSOMode::ShadowAlphaTest },

        { "ShadowSkinned", "ShadowSkinned",
          VertexLayoutCache::getAnimatedLayout(),
          PSOMode::ShadowOpaque },

        { "PostProcess", "PostProcess",
          kNoLayout, PSOMode::PostProcess },
        {
            "Water",
            "Water",
            VertexLayoutCache::getStaticLayout(),
            PSOMode::WaterBlend
        },
        {
            "Particles",
            "Particles",
            ParticleSystem::getInputLayout(),
            PSOMode::ParticleAdditive
        },
        {
            "Skybox",
            "Skybox",
            VertexLayoutCache::getStaticLayout(),
            PSOMode::Skybox
        },

        {
            "SkinnedOpaque",
            "SkinnedLit",
            VertexLayoutCache::getAnimatedLayout(),
            PSOMode::Opaque
        },
        {
            "StaticAlphaTest",
            "LitNormalAlphaTest",
            VertexLayoutCache::getStaticLayout(),
            PSOMode::AlphaTest
        },
        {
            "InstancedOpaque",
            "InstancedLit",
            VertexLayoutCache::getStaticInstancedLayout(),
            PSOMode::Opaque
        },
        {
            "InstancedAlphaTest",
            "InstancedAlphaTest",
            VertexLayoutCache::getStaticInstancedLayout(),
            PSOMode::AlphaTest
        }
    };

    for (const auto& p : kPSOs)
    {
        Shader* s = shaders.get(p.sh);

        if (!psos.createPSO(
            &core,
            p.pso,
            s->vs,
            s->ps,
            p.lay,
            p.mode))
            return 3;
    }

    // Create the shared unit cube and sphere
    // 创建共用的单位立方体和单位球体
    Cube unitCube;
    Sphere smoothSphere;

    if (!unitCube.init(&core) || !smoothSphere.init(&core))
        return 5;


    // Load line shaders and initialize the collision wireframe
    // 加载线框着色器并初始化碰撞线框
    if (!shaders.load(&core, "DebugLine", "shaders/DebugLineVS.hlsl",
        "shaders/DebugLinePS.hlsl", &shaderErr))
    {
        MessageBoxA(win.hwnd, shaderErr.c_str(), "Shader Error", MB_OK);
        return 2;
    }

    Shader* debugLineShader = shaders.get("DebugLine");
    if (!psos.createPSO(&core, "DebugWireframe",
        debugLineShader->vs, debugLineShader->ps,
        DebugWireframeBox::getInputLayout(), PSOMode::Wireframe))
    {
        return 3;
    }

    DebugWireframeBox wireBox;
    if (!wireBox.init(&core))
    {
        return 5;
    }

    // Load the courtyard textures and build material tables
    // 加载庭院纹理并创建材质表
    TextureManager textures;

    if (!textures.init(&core))
        return 4;
    ShadowMap shadowMap;
    RenderTarget mrt;

    if (!shadowMap.init(&core) || !mrt.init(&core, width, height))
        return 4;

    std::unordered_map<std::string, Material> materials;

    auto loadMat = [&](const char* name, const char* alb, const char* nrm)
        {
            Texture* a = alb ? textures.load(&core, std::string(name) + "_a",
                alb, true, &shaderErr) : nullptr;

            Texture* n = nrm ? textures.load(&core, std::string(name) + "_n",
                nrm, false, &shaderErr) : nullptr;

            if ((alb && !a) || (nrm && !n))
                return false;

            materials[name] = textures.createMaterial(&core, a, n);

            return materials[name].valid;
        };

    if (!loadMat("courtyard_stone",
        "assets/textures/courtyard_stone_albedo.png",
        "assets/textures/courtyard_stone_normal.png") ||

        !loadMat("ruin_brick",
            "assets/textures/ruin_brick_albedo.png",
            "assets/textures/ruin_brick_normal.png") ||

        !loadMat("relic_carved",
            "assets/textures/relic_carved_albedo.png",
            "assets/textures/relic_carved_normal.png") ||
     // Load the forest floor textures
     // 加载林地的贴图
        !loadMat("forest_floor",
            "assets/textures/forest_floor_albedo.png",
            "assets/textures/forest_floor_normal.png") ||

        !loadMat("grass_alpha",
            "assets/textures/grass_blades_rgba.png",
            nullptr) ||

        !loadMat("particle_glow",
            "assets/textures/particle_glow.png",
            nullptr) ||

        !loadMat("sky_day",
            "assets/textures/sky_day.png",
            nullptr) ||

        !loadMat("sky_dusk",
            "assets/textures/sky_dusk.png",
            nullptr) ||

        !loadMat("plain_white", nullptr, nullptr))
    {
        if (shaderErr.empty())
            shaderErr = "Material creation failed";

        MessageBoxA(win.hwnd, shaderErr.c_str(), "Texture Error", MB_OK);
        return 4;
    }

    Texture* waterNrm = textures.load(
        &core,
        "water_nrm",
        "assets/textures/water_normal.png",
        false,
        &shaderErr);

    if (!waterNrm)
        return 4;

    materials["water_normal"] =
        textures.createMaterial(&core, waterNrm);

    if (!materials["water_normal"].valid)
        return 4;

    auto getMat = [&](const std::string& n) -> const Material&
        {
            auto it = materials.find(n);

            return it != materials.end()
                ? it->second
                : materials.at("plain_white");
        };


    // Cache meshes across level changes
    // 切换关卡时复用网格

    std::unordered_map<
        std::string,
        std::unique_ptr<StaticMesh>> gemCache;

    auto getGem = [&](const std::string& p) -> StaticMesh*
        {
            if (p.empty())
                return nullptr;

            auto it = gemCache.find(p);

            if (it != gemCache.end())
                return it->second.get();

            auto sm = std::make_unique<StaticMesh>();

            if (!sm->load(&core, textures, p))
                return nullptr;

            StaticMesh* ptr = sm.get();

            gemCache[p] = std::move(sm);

            return ptr;
        };

    std::vector<RuntimeGem> gems;


    GrassTuft grassTuft;

    if (!grassTuft.init(&core))
        return 5;

    StaticMesh* forestModel = nullptr;

    InstanceBuffer treeInst, grassInst;

    bool useInst = true;

    bool useCull = true;

    // Load the shared mesh and store NPC instances
    // 加载共享网格并保存角色实例
    AnimatedMesh trexMesh;

    bool hasTRex = trexMesh.loadFromGEM(
        &core, textures, "assets/models/TRex/TRex.gem");

    std::vector<NPCController> npcs;

    bool prevLMB = false;
// Initialise the sky dome and particle buffers
// 初始化天空球与粒子缓冲区
    WaterSurface waterPool;
    ParticleSystem particles;
    Skybox skybox;

    if (!particles.init(&core) || !skybox.init(&core))
        return 5;

    // Store the level
    // 保存关卡
    LevelData level;
    Plane forestPlane, courtyardPlane;
    std::vector<RuntimeProp> props;
    CollisionWorld collision;
    Camera camera;
    std::string err;

    const AABB cubeBox(
        unitCube.mesh.boundsMin,
        unitCube.mesh.boundsMax);

    const AABB sphereBox(
        smoothSphere.mesh.boundsMin,
        smoothSphere.mesh.boundsMax);


    bool showWire = false;
    bool prevKey[256] = {};
    bool useNormal = true, usePOM = true, useMips = true;
    int mode = 0;

    auto pressed = [&](int vk)
        {
            bool down = win.isKeyDown(vk);
            bool newlyPressed = down && !prevKey[vk];
            prevKey[vk] = down;
            return newlyPressed;
        };

    // Rebuild the scene and reset the player
    // 加载关卡时重建场景并重置玩家出生点

    auto loadLevel = [&](const std::string& path) -> bool
        {
            core.flushGraphicsQueue();

            LevelData parsed;

            if (!LevelLoader::loadFromFile(path, parsed, &err))
                return false;

            level = parsed;
            // Configure the water grid and particle emitter
            // 配置关卡水面网格与粒子发射器
            if (!waterPool.init(
                &core,
                48, 36,
                level.waterWidth,
                level.waterDepth,
                level.waterPos))
                return false;

            particles.configure(
                level.heroRelicPos,
                level.pointLightColor);

            if (!forestPlane.init(&core,
                level.forestFloorHalfW,
                level.forestFloorHalfD,
                level.forestFloorUV) ||
                !courtyardPlane.init(&core,
                    level.courtyardHalfW,
                    level.courtyardHalfD,
                    level.courtyardUV))
                return false;

            props.clear();
            collision.clear();

            collision.setArenaBounds(
                level.arenaMinX,
                level.arenaMaxX,
                level.arenaMinZ,
                level.arenaMaxZ);

            for (const auto& pd : level.props)
            {
                bool sph = (pd.shape == "sphere");

                Matrix w = pd.buildWorldMatrix();

                AABB wb = AABB::transformByMatrix(
                    sph ? sphereBox : cubeBox, w);

                props.push_back({
                    sph,
                    w,
                    wb,
                    { pd.tint, pd.specPower },
                    pd.materialName,
                    pd.uvScale,
                    pd.specStrength
                    });

                if (pd.collide)
                    collision.addCollider(wb, pd.tag);
            }

     // Place static models 
     // 摆放静态模型

            gems.clear();

            for (const auto& sg : level.staticGems)
            {
                if (StaticMesh* m = getGem(sg.gemPath))
                {
                    Matrix w =
                        Matrix::translation(sg.position)
                        * Matrix::rotationY(
                            sg.yawDeg * CGMath::DEG2RAD)
                        * Matrix::scaling(sg.scale);

                    gems.push_back({
                        m,
                        w,
                        AABB::transformByMatrix(
                            { m->boundsMin, m->boundsMax },
                            w)
                        });

                    if (sg.collide)
                    {
                        collision.addCollider({
                            {
                                sg.position.x - 0.65f,
                                0,
                                sg.position.z - 0.65f
                            },
                            {
                                sg.position.x + 0.65f,
                                3.2f,
                                sg.position.z + 0.65f
                            }
                            }, sg.tag);
                    }
                }
            }

            // Place pine trees
            // 摆放松树

            if ((forestModel = getGem(level.forestGemPath))
                != nullptr)
            {
                std::vector<Matrix> mats;

                std::mt19937 rng(level.forestSeed);

                std::uniform_real_distribution<float>
                    posD(level.forestMinXZ,
                        level.forestMaxXZ),

                    yawD(0, CGMath::TWO_PI),

                    sclD(level.forestMinScale,
                        level.forestMaxScale);

                for (int t = 0;
                    (int)mats.size() < level.forestCount
                    && t < level.forestCount * 25;
                    ++t)
                {
                    float x = posD(rng);
                    float z = posD(rng);

                    if (std::fabs(x) <
                        level.forestExcludeHalfXZ &&
                        std::fabs(z) <
                        level.forestExcludeHalfXZ)
                        continue;

                    float s = sclD(rng);

                    mats.push_back(
                        Matrix::translation(
                            { x, -0.02f, z })
                        * Matrix::rotationY(yawD(rng))
                        * Matrix::scaling(
                            s * level.forestGemBaseScale));

                    const float r = 0.42f * s;

                    if (x + r >= collision.minX &&
                        x - r <= collision.maxX &&
                        z + r >= collision.minZ &&
                        z - r <= collision.maxZ)
                    {
                        collision.addCollider({
                            { x - r, 0, z - r },
                            { x + r, 3.5f * s, z + r }
                            }, "Tree");
                    }
                }

                if (!treeInst.init(
                    &core,
                    mats,
                    {
                        forestModel->boundsMin,
                        forestModel->boundsMax
                    },
                    0.55f))
                    return false;
            }
            // Place grass
            // 生成草丛

            std::vector<Matrix> gMats;

            std::mt19937 grng(level.grassSeed);

            std::uniform_real_distribution<float>
                yawD(0, CGMath::TWO_PI),

                sclD(0.75f, 1.35f),

                eD(-(level.grassBorderEdge + 3.0f),
                    level.grassBorderEdge + 3.0f),

                oD(-level.grassOuterRange,
                    level.grassOuterRange);

            for (int i = 0;
                i < level.grassBorderCount;
                ++i)
            {
                float j =
                    (float)(grng() % 1000)
                    / 1000.0f * 3.2f;

                float x = eD(grng);
                float z = eD(grng);

                if (i % 4 == 0)
                    z = level.grassBorderEdge + j;

                else if (i % 4 == 1)
                    z = -level.grassBorderEdge - j;

                else if (i % 4 == 2)
                    x = level.grassBorderEdge + j;

                else
                    x = -level.grassBorderEdge - j;

                gMats.push_back(
                    Matrix::translation(
                        { x, -0.01f, z })
                    * Matrix::rotationY(yawD(grng))
                    * Matrix::scaling(sclD(grng)));
            }

            for (const auto& t : level.explicitTufts)
            {
                gMats.push_back(
                    Matrix::translation(t.position)
                    * Matrix::rotationY(yawD(grng))
                    * Matrix::scaling(t.scale));
            }

            for (int t = 0, a = 0;
                a < level.grassOuterCount
                && t < level.grassOuterCount * 10;
                ++t)
            {
                float x = oD(grng);
                float z = oD(grng);

                if (std::fabs(x) <
                    level.grassBorderEdge + 0.3f &&
                    std::fabs(z) <
                    level.grassBorderEdge + 0.3f)
                    continue;

                gMats.push_back(
                    Matrix::translation(
                        { x, -0.02f, z })
                    * Matrix::rotationY(yawD(grng))
                    * Matrix::scaling(sclD(grng)));

                ++a;
            }

            if (!grassInst.init(
                &core,
                gMats,
                {
                    grassTuft.mesh.boundsMin,
                    grassTuft.mesh.boundsMax
                },
                0.40f))
                return false;

            // Spawn stationary NPCs
            // 按关卡数据生成固定角色
            npcs.clear();

            if (hasTRex)
            {
                for (const auto& nd : level.npcs)
                {
                    NPCController n;

                    n.scale = nd.scale;
                    n.attackRadius = nd.attackRadius;
                    n.interactRadius = nd.interactRadius;

                    n.init(
                        trexMesh,
                        nd.position,
                        nd.yawDeg * CGMath::DEG2RAD);

                    npcs.push_back(n);
                }
            }

            camera.setSpawn(
                level.playerSpawnPos,
                level.playerSpawnYaw,
                level.playerSpawnPitch);

            return true;
        };

    if (!loadLevel("levels/level1.lvl"))
        return 6;



    Matrix proj = Matrix::perspective(0.1f, 200.0f, (float)width / (float)height, 58.0f);
    float simTime = 0.0f;
    bool useShd = true;

    Timer rawTimer;
    FrameLogger logger;

    float fpsAcc = 0.0f;
    int fpsN = 0;

    while (!win.quit)
    {
        win.processMessages();
        // Stop before drawing another frame
        // 收到退出请求后停止绘制下一帧
        if (win.quit || win.keys[VK_ESCAPE])
            break;

        float dt = timer.dt();
        // Update camera movement and view matrix
        // 更新相机移动与观察矩阵
        if (pressed(VK_F1))
            showWire = !showWire;

        if (pressed(VK_F3))
            camera.cycleMode();
        // Switch mapping, MIP filtering and debug views
        // 切换贴图效果、MIP 过滤与调试视图
        if (pressed(VK_F2))
            useNormal = !useNormal;

        if (pressed('P'))
            usePOM = !usePOM;

        if (pressed(VK_F9))
            useMips = !useMips;

        if (win.isKeyDown('1')) mode = 0;
        if (win.isKeyDown('2')) mode = 1;
        if (win.isKeyDown('3')) mode = 2;
        if (win.isKeyDown('4')) mode = 3;

        if (pressed(VK_F5))
        {
            if (logger.recording)
            {
                if (!logger.stopAndExportCSV("perf_frames.csv"))
                    MessageBoxA(win.hwnd,
                        "Could not export perf_frames.csv",
                        "Frame Logger",
                        MB_OK | MB_ICONERROR);
            }
            else
                logger.start();
        }

        if (pressed(VK_F6))
            useShd = !useShd;
     

        // Reload level 1 with F7 and level 2 with F8
        // 按 F7 重载第一关，按 F8 重载第二关
        if (pressed(VK_F7))
            loadLevel("levels/level1.lvl");

        if (pressed(VK_F8))
            loadLevel("levels/level2.lvl");


        // Reset the player and NPCs
        // 重置玩家与角色
        if (pressed('R'))
        {
            camera.setSpawn(
                level.playerSpawnPos,
                level.playerSpawnYaw,
                level.playerSpawnPitch);

            collision.resetHitFlags();

            for (auto& n : npcs)
                n.reset();
        }

        camera.update(win, collision, dt);

        // Handle interaction and update NPC animations
        // 处理交互并更新角色动画
        bool eKey = pressed('E');

        bool lmb = win.mouseButtons[0] && !prevLMB;

        prevLMB = win.mouseButtons[0];

        if (eKey || lmb)
        {
            Vec3 cp = camera.getCameraPosition(&collision);

            for (auto& n : npcs)
            {
                n.triggerInteraction(
                    camera.playerPos,
                    cp,
                    camera.getForward(),
                    lmb && !eKey,
                    &collision);
            }
        }

        for (auto& n : npcs)
            n.update(dt, camera.playerPos);

        const Matrix view = camera.getViewMatrix(&collision);
        const Matrix vp = proj * view;

        // Toggle tree instancing
        // 切换松树实例化

        if (pressed(VK_F4))
            useInst = !useInst;

        if (pressed(VK_F10))
            useCull = !useCull;

        const Frustum frustum =
            Frustum::fromViewProj(vp);

        // Update the lights and bind the scene pipeline
        // 更新光源并绑定场景管线
        simTime += dt;

        const Vec3 camPos = camera.getCameraPosition(&collision);


        const Matrix heroW =
            Matrix::translation(level.heroRelicPos)
            * Matrix::rotationY(
                simTime * level.heroRelicSpinSpeed)
            * Matrix::rotationX(0.32f)
            * Matrix::scaling(level.heroRelicScale);

        const Vec4 ptPos(
            level.pointLightBasePos.x
            + std::cos(simTime * 0.9f) * 2.0f,
            level.pointLightBasePos.y,
            level.pointLightBasePos.z
            + std::sin(simTime * 0.9f) * 2.0f,
            level.pointLightRadius);

        const Vec4 sunDirP(
            level.sunDir, (float)mode);

        const Vec4 sunColP(
            level.sunColor, useMips ? 1.0f : 0.0f);

        const Vec4 ambColP(
            level.ambientSky, 1.0f);

        const Vec4 ptColP(
            level.pointLightColor, 1.0f);

// Light projection
// 光源投影
        const Matrix lightVP =
            ShadowMap::computeLightVP(level.sunDir);

        const Vec4 shdP(
            useShd ? 1.0f : 0.0f,
            0.0020f,
            1.0f / (float)ShadowMap::kResolution,
            usePOM ? 0.024f : 0.0f);
       

        core.beginFrame(
            level.clearColor.x,
            level.clearColor.y,
            level.clearColor.z,
            1.0f);


        particles.update(&core, dt, simTime);
// Draw static shadow casters
// 绘制静态物体的阴影
        int dc = 0;

        if (useShd)
        {
            shadowMap.beginPass(&core);

            psos.bind(&core, "ShadowStatic");

            shaders.updateConstantVS(
                "ShadowStatic",
                "staticMeshBuffer",
                "VP",
                &lightVP);

            auto castS = [&](const Mesh& m, const Matrix& w)
                {
                    Matrix id;

                    shaders.updateConstantVS(
                        "ShadowStatic",
                        "staticMeshBuffer",
                        "W",
                        &w);

                    shaders.updateConstantVS(
                        "ShadowStatic",
                        "staticMeshBuffer",
                        "W_InvTranspose",
                        &id);

                    shaders.apply(&core, "ShadowStatic");

                    m.draw(&core);
                    ++dc;
                };

            for (const auto& p : props)
                castS(
                    p.isSphere ? smoothSphere.mesh : unitCube.mesh,
                    p.world);

            for (const auto& g : gems)
                for (const auto& sub : g.model->submeshes)
                    if (!sub.isAlphaTested)
                        castS(*sub.mesh, g.world);

            castS(unitCube.mesh, heroW);

            // Draw trunk

            if (forestModel && treeInst.instanceCount)
            {
                psos.bind(&core, "ShadowInstanced");

                Vec4 nw(simTime, 0, 1.6f, 2.0f);

                shaders.updateConstantVS(
                    "ShadowInstanced",
                    "instancedVSBuffer",
                    "VP",
                    &lightVP);

                shaders.updateConstantVS(
                    "ShadowInstanced",
                    "instancedVSBuffer",
                    "windParams",
                    &nw);

                shaders.apply(&core, "ShadowInstanced");

                for (const auto& sub : forestModel->submeshes)
                {
                    if (sub.isAlphaTested)
                        continue;

                    treeInst.drawAllInstanced(
                        &core, *sub.mesh);

                    ++dc;
                }

                psos.bind(&core, "ShadowInstancedAlpha");

                Vec4 tw(
                    simTime,
                    useInst ? 0.14f : 0.0f,
                    1.55f,
                    1.2f);

                shaders.updateConstantVS(
                    "ShadowInstancedAlpha",
                    "instancedVSBuffer",
                    "VP",
                    &lightVP);

                shaders.updateConstantVS(
                    "ShadowInstancedAlpha",
                    "instancedVSBuffer",
                    "windParams",
                    &tw);

                for (const auto& sub : forestModel->submeshes)
                {
                    if (!sub.isAlphaTested)
                        continue;

                    shaders.updateTexturePS(
                        &core,
                        "ShadowInstancedAlpha",
                        "albedoTex",
                        sub.material.heapOffset);

                    shaders.apply(
                        &core,
                        "ShadowInstancedAlpha");

                    treeInst.drawAllInstanced(
                        &core, *sub.mesh);

                    ++dc;
                }
            }

            if (!npcs.empty() && hasTRex)
            {
                psos.bind(&core, "ShadowSkinned");

                shaders.updateConstantVS(
                    "ShadowSkinned",
                    "animatedMeshBuffer",
                    "VP",
                    &lightVP);

                for (const auto& n : npcs)
                {
                    Matrix w = n.getWorldMatrix(), id;

                    shaders.updateConstantVS(
                        "ShadowSkinned",
                        "animatedMeshBuffer",
                        "W",
                        &w);

                    shaders.updateConstantVS(
                        "ShadowSkinned",
                        "animatedMeshBuffer",
                        "W_InvTranspose",
                        &id);

                    shaders.updateConstantVS(
                        "ShadowSkinned",
                        "animatedMeshBuffer",
                        "bones",
                        n.instance.matrices);

                    shaders.apply(&core, "ShadowSkinned");

                    for (const auto& sub : trexMesh.submeshes)
                    {
                        sub.mesh->draw(&core);
                        ++dc;
                    }
                }
            }

            shadowMap.endPass(&core);
        }


// Bind scene targets and the shadow map
// 绑定场景渲染目标与阴影贴图

        mrt.beginPass(&core);

        core.beginRenderPass();

        shaders.updateTexturePS(
            &core,
            "LitNormal",
            "shadowMap",
            shadowMap.srvHeapOffset);

        // Update visible trees and grass
        // 更新当前帧可见的松树与草丛

        treeInst.updateFrustumCulling(
            &core, frustum, useCull);

        grassInst.updateFrustumCulling(
            &core, frustum, useCull);

        psos.bind(&core, "OpaqueLitNormal");

        shaders.updateConstantVS(
            "LitNormal", "staticMeshBuffer", "VP", &vp);




        // Bind the material and draw static mesh
        // 绑定材质并绘制静态网格
        auto setLit = [&](const char* sh,
            const Material& mat,
            const Vec4& col,
            float uv,
            float spec,
            float nrmStr)
            {
                Vec4 cp(camPos, uv);

         // Pass the level point light intensity to the shader
         // 向着色器传入关卡点光源强度
                Vec4 lp(
                    useNormal ? 1.0f : 0.0f,
                    spec,
                    nrmStr,
                    level.pointLightIntensity);



                shaders.updateTexturePS(
                    &core, sh, "albedoTex", mat.heapOffset);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "baseColor", &col);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "sunDir", &sunDirP);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "cameraPos", &cp);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "pointLightPos", &ptPos);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "lightParams", &lp);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "sunColor", &sunColP);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "ambientColor", &ambColP);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "pointLightColor", &ptColP);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "lightVP", &lightVP);

                shaders.updateConstantPS(
                    sh, "materialBuffer", "shadowParams", &shdP);
            };
        const float pineClipRadius =
            camera.thirdPerson ? 4.0f : 0.0f;

        auto setFoliageClip = [&shaders](
            const char* sh,
            float radius)
            {
                shaders.updateConstantPS(
                    sh,
                    "materialBuffer",
                    "foliageClipRadius",
                    &radius);
            };

        auto drawStatic = [&](const Mesh& m,
            const Matrix& w,
            const Vec4& col,
            const Material& mat,
            float uv,
            float spec,
            float nrm = 1.0f)
            {
                Matrix invT = w.invert().transpose();

                shaders.updateConstantVS(
                    "LitNormal", "staticMeshBuffer", "W", &w);

                shaders.updateConstantVS(
                    "LitNormal", "staticMeshBuffer",
                    "W_InvTranspose", &invT);

                setLit("LitNormal", mat, col, uv, spec, nrm);

                shaders.apply(&core, "LitNormal");

                m.draw(&core);

                ++dc;
            };



        drawStatic(
            forestPlane.mesh,
            Matrix::translation({ 0, -0.02f, 0 }),
            { 0.95f, 0.98f, 0.92f, 16 },
            getMat(level.forestFloorMat),
            1, 0.18f);

        drawStatic(
            courtyardPlane.mesh,
            Matrix::Identity(),
            { 1, 1, 1, 32 },
            getMat(level.courtyardMat),
            1, 0.45f, 1.15f);

        for (const auto& p : props)
        {
            if (useCull &&
                !frustum.intersectsAABB(p.box))
                continue;
            drawStatic(
                p.isSphere ? smoothSphere.mesh : unitCube.mesh,
                p.world,
                p.col,
                getMat(p.mat),
                p.uv,
                p.spec,
                1.15f);
        }

        drawStatic(
            unitCube.mesh,
            heroW,
            { 1, 0.96f, 0.92f, 56 },
            getMat(level.heroRelicMat),
            1, 0.70f, 1.25f);

        drawStatic(
            smoothSphere.mesh,
            Matrix::translation(ptPos.xyz())
            * Matrix::scaling(0.16f),
            { level.pointLightColor * 1.8f, 16 },
            getMat("plain_white"),
            1, 0, 0);


        // Draw the third-person player 
        // 绘制第三人称玩家
        if (camera.thirdPerson)
        {
            drawStatic(
                unitCube.mesh,
                Matrix::translation(
                    camera.playerPos + Vec3(0, 0.72f, 0))
                * Matrix::rotationY(camera.yaw)
                * Matrix::scaling({ 0.36f, 0.72f, 0.28f }),
                { 0.18f, 0.46f, 0.85f, 32 },
                getMat("plain_white"),
                1, 0.35f, 0);

            drawStatic(
                smoothSphere.mesh,
                Matrix::translation(
                    camera.playerPos + Vec3(0, 1.58f, 0))
                * Matrix::rotationY(camera.yaw)
                * Matrix::scaling(0.22f),
                { 0.92f, 0.76f, 0.62f, 24 },
                getMat("plain_white"),
                1, 0.25f, 0);
        }

        for (const auto& g : gems)
        {
            if (!useCull ||
                frustum.intersectsAABB(g.box))
            {
                for (const auto& s : g.model->submeshes)
                {
                    if (!s.isAlphaTested)
                    {
                        drawStatic(
                            *s.mesh,
                            g.world,
                            { 1, 1, 1, 24 },
                            s.material,
                            1,
                            0.25f,
                            1.10f);
                    }
                }
            }
        }

        bool anyStaticAlpha = false;

        for (const auto& g : gems)
        {
            for (const auto& s : g.model->submeshes)
            {
                if (s.isAlphaTested)
                    anyStaticAlpha = true;
            }
        }

        if (anyStaticAlpha)
        {
            psos.bind(&core, "StaticAlphaTest");

            shaders.updateConstantVS(
                "LitNormalAlphaTest",
                "staticMeshBuffer",
                "VP",
                &vp);

            for (const auto& g : gems)
            {
                if (!useCull ||
                    frustum.intersectsAABB(g.box))
                {
                    for (const auto& s : g.model->submeshes)
                    {
                        if (s.isAlphaTested)
                        {
                            Matrix invT =
                                g.world.invert().transpose();

                            shaders.updateConstantVS(
                                "LitNormalAlphaTest",
                                "staticMeshBuffer",
                                "W",
                                &g.world);

                            shaders.updateConstantVS(
                                "LitNormalAlphaTest",
                                "staticMeshBuffer",
                                "W_InvTranspose",
                                &invT);

                            setLit(
                                "LitNormalAlphaTest",
                                s.material,
                                { 1, 1, 1, 24 },
                                1,
                                0.15f,
                                1.0f);
                            setFoliageClip("LitNormalAlphaTest", 0.0f);

                            shaders.apply(
                                &core,
                                "LitNormalAlphaTest");

                            s.mesh->draw(&core);

                            ++dc;
                        }
                    }
                }
            }
        }

        // Draw trunks in batches or draw each tree separately
        // 批量绘制树干或逐棵绘制松树

        if (forestModel && useInst)
        {
            psos.bind(&core, "InstancedOpaque");

            shaders.updateConstantVS(
                "InstancedLit",
                "instancedVSBuffer",
                "VP",
                &vp);

            Vec4 nw(simTime, 0, 1.6f, 2.0f);

            for (const auto& s : forestModel->submeshes)
            {
                if (s.isAlphaTested)
                    continue;

                shaders.updateConstantVS(
                    "InstancedLit",
                    "instancedVSBuffer",
                    "windParams",
                    &nw);

                setLit(
                    "InstancedLit",
                    s.material,
                    { 1, 1, 1, 20 },
                    1,
                    0.18f,
                    1.15f);

                shaders.apply(
                    &core,
                    "InstancedLit");

                treeInst.drawInstanced(
                    &core,
                    *s.mesh);

                if (treeInst.visibleCount) ++dc;
            }
        }
        else if (forestModel)
        {
            psos.bind(&core, "OpaqueLitNormal");

            for (const auto& s : forestModel->submeshes)
            {
                if (s.isAlphaTested)
                    continue;

                for (unsigned int i :
                treeInst.visibleIndices)
                {
                    drawStatic(
                        *s.mesh,
                        treeInst.transforms[i],
                        { 1, 1, 1, 20 },
                        s.material,
                        1,
                        0.18f,
                        1.15f);
                }
            }

            psos.bind(&core, "StaticAlphaTest");

            shaders.updateConstantVS(
                "LitNormalAlphaTest",
                "staticMeshBuffer",
                "VP",
                &vp);

            for (const auto& s : forestModel->submeshes)
            {
                if (!s.isAlphaTested)
                    continue;

                setLit(
                    "LitNormalAlphaTest",
                    s.material,
                    { 1.02f, 1.06f, 0.98f, 24 },
                    1,
                    0.15f,
                    1.0f);
                setFoliageClip(
                    "LitNormalAlphaTest",
                    pineClipRadius);

                for (unsigned int i :
                treeInst.visibleIndices)
                {
                    Matrix w =
                        treeInst.transforms[i];

                    Matrix invT =
                        w.invert().transpose();

                    shaders.updateConstantVS(
                        "LitNormalAlphaTest",
                        "staticMeshBuffer",
                        "W",
                        &w);

                    shaders.updateConstantVS(
                        "LitNormalAlphaTest",
                        "staticMeshBuffer",
                        "W_InvTranspose",
                        &invT);

                    shaders.apply(
                        &core,
                        "LitNormalAlphaTest");

                    s.mesh->draw(&core);

                    ++dc;
                }
            }
        }

        // Animate pine foliage and grass
        // 动画化松针与草叶风摆

        psos.bind(&core, "InstancedAlphaTest");

        shaders.updateConstantVS(
            "InstancedAlphaTest",
            "instancedVSBuffer",
            "VP",
            &vp);

        if (forestModel && useInst)
        {
            Vec4 tw(
                simTime,
                0.14f,
                1.55f,
                1.2f);

            for (const auto& s : forestModel->submeshes)
            {
                if (!s.isAlphaTested)
                    continue;

                shaders.updateConstantVS(
                    "InstancedAlphaTest",
                    "instancedVSBuffer",
                    "windParams",
                    &tw);

                setLit(
                    "InstancedAlphaTest",
                    s.material,
                    { 1.02f, 1.06f, 0.98f, 24 },
                    1,
                    0.15f,
                    1.0f);
                setFoliageClip(
                    "InstancedAlphaTest",
                    pineClipRadius);

                shaders.apply(
                    &core,
                    "InstancedAlphaTest");

                treeInst.drawInstanced(
                    &core,
                    *s.mesh);

                if (treeInst.visibleCount) ++dc;
            }
        }

        {
            Vec4 gw(
                simTime,
                0.24f,
                2.35f,
                -1.0f);

            shaders.updateConstantVS(
                "InstancedAlphaTest",
                "instancedVSBuffer",
                "windParams",
                &gw);

            setLit(
                "InstancedAlphaTest",
                getMat("grass_alpha"),
                { 1.00f, 1.04f, 0.94f, 16 },
                1,
                0.10f,
                1.0f);
            setFoliageClip("InstancedAlphaTest", 0.0f);

            shaders.apply(
                &core,
                "InstancedAlphaTest");

            grassInst.drawInstanced(
                &core,
                grassTuft.mesh);

            if (grassInst.visibleCount) ++dc;
        }

        // Draw skinned characters
        // 绘制蒙皮角色
        if (!npcs.empty() && hasTRex)
        {
            psos.bind(&core, "SkinnedOpaque");

            shaders.updateConstantVS(
                "SkinnedLit",
                "animatedMeshBuffer",
                "VP",
                &vp);

            for (const auto& n : npcs)
            {
                AABB cb = n.getWorldAABB();

                cb.min -= Vec3(2.8f, 0.2f, 2.8f);
                cb.max += Vec3(2.8f, 1.2f, 2.8f);

                if (useCull && !frustum.intersectsAABB(cb))
                    continue;

                Matrix w = n.getWorldMatrix();

                Matrix invT = w.invert().transpose();

                float f = n.hitFlashTimer / 0.45f;

                shaders.updateConstantVS(
                    "SkinnedLit",
                    "animatedMeshBuffer",
                    "W",
                    &w);

                shaders.updateConstantVS(
                    "SkinnedLit",
                    "animatedMeshBuffer",
                    "W_InvTranspose",
                    &invT);

                shaders.updateConstantVS(
                    "SkinnedLit",
                    "animatedMeshBuffer",
                    "bones",
                    n.instance.matrices);

                setLit(
                    "SkinnedLit",
                    getMat("relic_carved"),
                    {
                        1 + f * 1.1f,
                        1 + f * 0.75f,
                        1 + f * 0.35f,
                        40
                    },
                    1,
                    0.55f,
                    1.25f);

                shaders.apply(&core, "SkinnedLit");

                trexMesh.draw(
                    &core,
                    shaders,
                    "SkinnedLit",
                    &getMat("relic_carved"));

                dc += static_cast<int>(trexMesh.submeshes.size());
            }
        }
// Draw water, sky and particles
// 绘制水面、天空与粒子
        waterPool.draw(
            &core,
            psos,
            shaders,
            vp,
            camPos,
            level.sunDir,
            level.sunColor,
            level.skyZenith,
            level.skyHorizon,
            getMat("water_normal"),
            simTime);

        skybox.draw(
            &core,
            psos,
            shaders,
            view,
            proj,
            getMat(level.skyTextureMat));

        particles.draw(
            &core,
            psos,
            shaders,
            vp,
            camPos,
            getMat("particle_glow"));

        dc += 3;

        if (showWire)
        {
            psos.bind(&core, "DebugWireframe");

            for (const auto& c : collision.colliders)
            {
                Vec4 color = c.activeHit
                    ? Vec4(1.0f, 0.18f, 0.18f, 1.0f)
                    : Vec4(0.2f, 1.0f, 0.35f, 1.0f);

                wireBox.drawBox(&core, shaders,
                    c.worldBox, vp, color);

                ++dc;
            }

            // Draw NPC bounds
            // 绘制角色包围盒
            for (const auto& n : npcs)
            {
                wireBox.drawBox(
                    &core,
                    shaders,
                    n.getWorldAABB(),
                    vp,
                    Vec4(0.2f, 0.85f, 1, 1));

                ++dc;
            }

            AABB playerBox = AABB::fromFeet(
                camera.playerPos, 0.45f, 1.80f);

            wireBox.drawBox(&core, shaders,
                playerBox, vp, Vec4(1.0f, 1.0f, 0.0f, 1.0f));

            ++dc;
        }

// Post-process the scene with a fullscreen triangle
// 使用全屏三角形处理场景画面

        mrt.endPass(&core);

        core.beginRenderPass();

        psos.bind(&core, "PostProcess");

        Vec4 postP(
            (float)mode,
            1.0f / width,
            1.0f / height,
            0.70f);

        shaders.updateTexturePS(
            &core,
            "PostProcess",
            "colourTex",
            mrt.srvHeapOffset);

        shaders.updateConstantPS(
            "PostProcess",
            "postProcessBuffer",
            "postParams",
            &postP);

        shaders.apply(&core, "PostProcess");

        core.getCommandList()->IASetPrimitiveTopology(
            D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        core.getCommandList()->DrawInstanced(3, 1, 0, 0);

        ++dc;
        core.finishFrame();



// Record frame times and update the window title
// 记录帧耗时并更新窗口标题

        float rawDt = rawTimer.dt(10.0f);

        logger.record(rawDt, dc);

        fpsAcc += rawDt;
        ++fpsN;

        if (fpsAcc >= 0.5f)
        {
            float fps = (float)fpsN / fpsAcc;

            char buf[256];

            std::snprintf(
                buf,
                sizeof(buf),
                "ComputerGraphicGameProject [%s] | %.0f FPS (%.2f ms) | DC %d"
                " | Mode %d | Shd[F6] %s | Inst[F4] %s | Cull[F10] %s (%u/%u)%s",

                level.name.c_str(),

                fps,
                1000.0f / fps,
                dc,
                mode + 1,

                useShd ? "ON" : "OFF",
                useInst ? "ON" : "OFF",
                useCull ? "ON" : "OFF",

                treeInst.visibleCount,
                treeInst.instanceCount,

                logger.recording ? " | REC[F5]" : "");

            SetWindowTextA(win.hwnd, buf);

            fpsAcc = 0.0f;
            fpsN = 0;
        }
    }

    // Release scene resources
    // 等待 GPU 完成绘制并释放场景资源

    core.flushGraphicsQueue();
    gemCache.clear();
    wireBox.release();

    skybox.release();
    particles.release();
    waterPool.release();

    // Release the shared animated mesh
    // 释放共享动画网格
    trexMesh.release();

    // Release instance buffers and the shared grass mesh
    // 释放实例缓冲区和共享草丛网格

    grassInst.release();
    treeInst.release();
    grassTuft.release();

    smoothSphere.release();
    unitCube.release();
    courtyardPlane.release();
    forestPlane.release();

    textures.release();
    mrt.release();
    shadowMap.release();
    psos.release();
    shaders.release();
    core.shutdown();

    return 0;
}
