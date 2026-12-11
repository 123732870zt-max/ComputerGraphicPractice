
#include "Core/Window.h"
#include "Core/Core.h"
#include "Core/Timer.h"
#include "Core/Math.h"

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

    while (!win.quit)
    {
        win.processMessages();
        if (win.keys[VK_ESCAPE])
            break;

        float dt = timer.dt();
        (void)dt;
        core.beginFrame(0.0f, 0.25f, 0.6f, 1.0f);
        core.finishFrame();
    }

    core.shutdown();

    return 0;
}