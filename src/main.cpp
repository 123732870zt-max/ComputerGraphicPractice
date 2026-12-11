
#include "Core/Window.h"
#include "Core/Core.h"
#include "Core/Timer.h"
#include "Core/Math.h"
#include "Graphics/Shader.h"
#include "Graphics/PSO.h"
#include "Graphics/Primitives.h"
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    const int width = 1280;
    const int height = 720;

    Window win;
    if (!win.create(width, height, "ComputerGraphicGameProject - DX12"))
        return 1;
    // Init DX12 device and swapchain and frame timer  
    // 初始化 DX12 核心与帧计时器
    Core core;
    if (!core.init(win.hwnd, width, height))
        return 1;

    Timer timer;

    // Load shaders, build PSO, create primitives, and set preview camera 
    // 加载管线、生成几何体与预览相机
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

    Matrix proj = Matrix::perspective(0.1f, 200.0f, (float)width / (float)height, 58.0f);
    Matrix view = Matrix::lookAt(Vec3(0.0f, 3.2f, -6.5f), Vec3(0.0f, 0.8f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
    Matrix vp = proj * view;
    float simTime = 0.0f;

    while (!win.quit)
    {
        win.processMessages();
        if (win.keys[VK_ESCAPE])
            break;

        float dt = timer.dt();
        (void)dt;
        // Render ground plane, spinning cube, and orbiting sphere 
        // 渲染地面,自转立方体与公转球体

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

        core.finishFrame();
    }

    // Flush GPU and release meshes, PSOs, and shaders before Core shutdown 
    // 同步 GPU 并释放场景资源

    core.flushGraphicsQueue();
    ground.release();
    cube.release();
    sphere.release();
    psos.release();
    shaders.release();
    core.shutdown();

    return 0;
}