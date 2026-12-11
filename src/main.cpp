
#include "Core/Window.h"
#include "Core/Core.h"
#include "Core/Timer.h"
#include "Core/Math.h"
#include "Graphics/Shader.h"
#include "Graphics/PSO.h"
#include "Graphics/Primitives.h"
#include "Game/Camera.h"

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

    // Set up the solid rendering pipeline and meshes
    // 初始化实体渲染管线和网格
    ShaderManager shaders;
    PSOManager psos;
    psos.useMRT = false;

    std::string shaderErr;
    if (!shaders.load(&core, "StaticSolid", "shaders/StaticVS.hlsl", "shaders/DebugLinePS.hlsl", &shaderErr))
    {
        MessageBoxA(win.hwnd, shaderErr.c_str(), "Shader Error", MB_OK);
        core.shutdown();
        return 1;
    }
    if (!psos.createPSO(&core, "StaticSolid", shaders.get("StaticSolid")->vs, shaders.get("StaticSolid")->ps,
        VertexLayoutCache::getStaticLayout(), PSOMode::Opaque))
    {
        core.shutdown();
        return 1;
    }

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

        camera.update(win, collision, dt);

        const Matrix view = camera.getViewMatrix(&collision);
        const Matrix vp = proj * view;

        // Draw the ground, spinning cube and orbiting sphere
        // 绘制地面、自转立方体和公转球体

        simTime += dt;
        core.beginFrame(0.08f, 0.14f, 0.26f, 1.0f);
        core.beginRenderPass();
        psos.bind(&core, "StaticSolid");
        shaders.updateConstantVS("StaticSolid", "staticMeshBuffer", "VP", &vp);

        auto drawSolid = [&](const Mesh& m, const Matrix& w, const Vec4& col) {
            Matrix invT = w.invert().transpose();
            shaders.updateConstantVS("StaticSolid", "staticMeshBuffer", "W", &w);
            shaders.updateConstantVS("StaticSolid", "staticMeshBuffer", "W_InvTranspose", &invT);
            shaders.updateConstantPS("StaticSolid", "linePSBuffer", "lineColor", &col);
            shaders.apply(&core, "StaticSolid");
            m.draw(&core);
            };

        drawSolid(ground.mesh, Matrix(), Vec4(0.18f, 0.34f, 0.24f, 1.0f));
        Matrix cubeW = Matrix::translation(Vec3(0.0f, 1.1f, 0.0f)) * Matrix::rotationY(simTime) * Matrix::rotationX(0.35f);
        drawSolid(cube.mesh, cubeW, Vec4(0.88f, 0.68f, 0.22f, 1.0f));
        Matrix sphereW = Matrix::translation(Vec3(std::cos(simTime * 1.3f) * 2.6f, 1.0f, std::sin(simTime * 1.3f) * 2.6f));
        drawSolid(sphere.mesh, sphereW, Vec4(0.86f, 0.34f, 0.24f, 1.0f));

        // Draw obstacles, the third-person player and collision boxes
        // 绘制障碍物、第三人称玩家和碰撞线框

        for (const auto& c : collision.colliders)
        {
            const AABB& box = c.worldBox;

            Matrix world = Matrix::translation(box.center())
                * Matrix::scaling(box.size() / 1.6f);

            drawSolid(cube.mesh, world,
                Vec4(0.62f, 0.58f, 0.52f, 1.0f));
        }

        if (camera.thirdPerson)
        {
            Matrix playerW =
                Matrix::translation(camera.playerPos + Vec3(0, 0.72f, 0))
                * Matrix::rotationY(camera.yaw)
                * Matrix::scaling(Vec3(0.72f, 1.44f, 0.56f) / 1.6f);

            drawSolid(cube.mesh, playerW,
                Vec4(0.18f, 0.46f, 0.85f, 1.0f));

            Matrix headW =
                Matrix::translation(camera.playerPos + Vec3(0, 1.58f, 0))
                * Matrix::scaling(0.22f / 0.65f);

            drawSolid(sphere.mesh, headW,
                Vec4(0.92f, 0.76f, 0.62f, 1.0f));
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
    psos.release();
    shaders.release();
    core.shutdown();

    return 0;
}
