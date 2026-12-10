
#include "Core/Window.h"

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    const int width = 1280;
    const int height = 720;

    Window win;
    if (!win.create(width, height, "ComputerGraphicGameProject - DX12"))
        return 1;

    while (!win.quit)
    {
        win.processMessages();
        if (win.keys[VK_ESCAPE])
            break;
    }

    return 0;
}