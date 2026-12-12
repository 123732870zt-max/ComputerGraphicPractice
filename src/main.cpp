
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

    Plane ground;
    Cube cube;
    Sphere sphere;
    if (!ground.init(&core, 12.0f, 12.0f, 4.0f) || !cube.init(&core, 0.8f) || !sphere.init(&core, 20, 28, 0.65f))
    {
        core.shutdown();
        return 1;
    }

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


    // Set arena bounds and register obstacle colliders
    // 设置场地边界并注册障碍物碰撞盒
    CollisionWorld collision;
    collision.setArenaBounds(-12.0f, 12.0f, -12.0f, 12.0f);

    collision.addCollider(
        AABB({ -6.15f, 0.0f, -6.15f }, { -4.85f, 4.0f, -4.85f }), "Pillar_SW");
    collision.addCollider(
        AABB({ 4.85f, 0.0f, -6.15f }, { 6.15f, 4.0f, -4.85f }), "Pillar_SE");
    collision.addCollider(
        AABB({ -6.15f, 0.0f,  4.85f }, { -4.85f, 4.0f,  6.15f }), "Pillar_NW");
    collision.addCollider(
        AABB({ 4.85f, 0.0f,  4.85f }, { 6.15f, 4.0f,  6.15f }), "Pillar_NE");

    collision.addCollider(
        AABB({ -1.8f, 0.0f, -1.8f }, { 1.8f, 0.8f, 1.8f }), "CentralPedestal");


    // Camera and keyboard state
    // 相机与按键状态
    Camera camera;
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
        camera.update(win, collision, dt);

        const Matrix view = camera.getViewMatrix(&collision);
        const Matrix vp = proj * view;

        // Update the lights and bind the scene pipeline
        // 更新光源并绑定场景管线
        simTime += dt;

        const Vec3 camPos = camera.getCameraPosition(&collision);

        const Vec4 ptPos(
            std::cos(simTime * 0.9f) * 2.0f,
            2.9f,
            -1.2f + std::sin(simTime * 0.9f) * 2.0f,
            13.0f);

        const Vec4 sunDirP(
            0.72f, 0.56f, -0.40f, (float)mode);

        const Vec4 sunColP(
            3.40f, 3.15f, 2.80f, useMips ? 1.0f : 0.0f);

        const Vec4 ambColP(
            0.24f, 0.28f, 0.34f, 1.0f);

        const Vec4 ptColP(
            1.0f, 0.62f, 0.28f, 1.0f);

        const Matrix lightVP = Matrix::Identity();

        const Vec4 shdP(
            0.0f,
            0.0020f,
            1.0f / 2048.0f,
            usePOM ? 0.024f : 0.0f);

        core.beginFrame(0.11f, 0.24f, 0.44f, 1.0f);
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

                Vec4 lp(
                    useNormal ? 1.0f : 0.0f,
                    spec,
                    nrmStr,
                    12.0f);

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
            ground.mesh,
            Matrix::Identity(),
            { 1, 1, 1, 32 },
            getMat("courtyard_stone"),
            1, 0.45f, 1.15f);

        Matrix cubeW =
            Matrix::translation(Vec3(0.0f, 2.05f, 0.0f))
            * Matrix::rotationY(simTime)
            * Matrix::rotationX(0.35f);

        drawStatic(
            cube.mesh,
            cubeW,
            { 1, 0.96f, 0.92f, 56 },
            getMat("relic_carved"),
            1, 0.70f, 1.25f);

        Matrix sphereW =
            Matrix::translation(Vec3(
                std::cos(simTime * 1.3f) * 2.6f,
                1.5f,
                std::sin(simTime * 1.3f) * 2.6f));

        drawStatic(
            sphere.mesh,
            sphereW,
            { 0.65f, 0.88f, 1.0f, 64 },
            getMat("relic_carved"),
            2, 0.65f, 1.15f);



        // Draw the brick pillars, stone pedestal and player
        // 绘制砖柱、石质基座与玩家
        for (const auto& c : collision.colliders)
        {
            const AABB& box = c.worldBox;

            Matrix world = Matrix::translation(box.center())
                * Matrix::scaling(box.size() / 1.6f);

            if (c.tag == "CentralPedestal")
            {
                drawStatic(
                    cube.mesh,
                    world,
                    { 0.95f, 0.92f, 0.88f, 24 },
                    getMat("courtyard_stone"),
                    1, 0.35f, 1.15f);
            }
            else
            {
                drawStatic(
                    cube.mesh,
                    world,
                    { 1, 0.98f, 0.95f, 28 },
                    getMat("ruin_brick"),
                    1, 0.35f, 1.15f);
            }
        }

        if (camera.thirdPerson)
        {
            Matrix playerW =
                Matrix::translation(camera.playerPos + Vec3(0, 0.72f, 0))
                * Matrix::rotationY(camera.yaw)
                * Matrix::scaling(Vec3(0.72f, 1.44f, 0.56f) / 1.6f);

            drawStatic(
                cube.mesh,
                playerW,
                { 0.18f, 0.46f, 0.85f, 32 },
                getMat("plain_white"),
                1, 0.35f, 0);

            Matrix headW =
                Matrix::translation(camera.playerPos + Vec3(0, 1.58f, 0))
                * Matrix::scaling(0.22f / 0.65f);

            drawStatic(
                sphere.mesh,
                headW,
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
    ground.release();
    cube.release();
    sphere.release();

    // Release textures after GPU completion
    // 等待 GPU 完成后释放纹理
    textures.release();
    psos.release();
    shaders.release();
    core.shutdown();

    return 0;
}
