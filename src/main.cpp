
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
    psos.useMRT = false;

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

        !loadMat("plain_white", nullptr, nullptr))
    {
        if (shaderErr.empty())
            shaderErr = "Material creation failed";

        MessageBoxA(win.hwnd, shaderErr.c_str(), "Texture Error", MB_OK);
        return 4;
    }

    auto getMat = [&](const std::string& n) -> const Material&
        {
            auto it = materials.find(n);

            return it != materials.end()
                ? it->second
                : materials.at("plain_white");
        };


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

    while (!win.quit)
    {
        win.processMessages();
        if (win.keys[VK_ESCAPE])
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

        if (win.isKeyDown('1'))
            mode = 0;

        if (win.isKeyDown('2'))
            mode = 1;

        if (win.isKeyDown('3'))
            mode = 2;

        // Reload level one with F7 and level two with F8
        // 按 F7 重载第一关，按 F8 重载第二关
        if (pressed(VK_F7))
            loadLevel("levels/level1.lvl");

        if (pressed(VK_F8))
            loadLevel("levels/level2.lvl");


        camera.update(win, collision, dt);

        const Matrix view = camera.getViewMatrix(&collision);
        const Matrix vp = proj * view;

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


        const Matrix lightVP = Matrix::Identity();

        const Vec4 shdP(
            0.0f,
            0.0020f,
            1.0f / 2048.0f,
            usePOM ? 0.024f : 0.0f);

        core.beginFrame(
            level.clearColor.x,
            level.clearColor.y,
            level.clearColor.z,
            1.0f);


        core.beginRenderPass();

        shaders.updateTexturePS(
            &core, "LitNormal", "shadowMap",
            textures.defaultWhite->heapOffset);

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
            }

            AABB playerBox = AABB::fromFeet(
                camera.playerPos, 0.45f, 1.80f);

            wireBox.drawBox(&core, shaders,
                playerBox, vp, Vec4(1.0f, 1.0f, 0.0f, 1.0f));
        }

        core.finishFrame();
    }

    // Wait for the GPU and release scene resources
    // 等待 GPU 完成绘制并释放场景资源

    core.flushGraphicsQueue();
    wireBox.release();

    // Release both shared meshes and both floors
    // 释放两个共用网格和两层地面

    smoothSphere.release();
    unitCube.release();
    courtyardPlane.release();
    forestPlane.release();

    // Release textures after GPU completion
    // 等待 GPU 完成后释放纹理

    textures.release();
    psos.release();
    shaders.release();
    core.shutdown();

    return 0;
}
