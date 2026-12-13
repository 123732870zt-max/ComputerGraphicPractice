#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <string>

// Unpack mouse X/Y coordinates
// 解包鼠标坐标
#define WINDOW_GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#define WINDOW_GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))

// Window class declaration 
// 窗口类定义
class Window
{
public:
    HWND hwnd = nullptr;
    HINSTANCE hinstance = nullptr;
    std::string name;
    int width = 0;
    int height = 0;

    bool keys[256] = {};
    int mousex = 0;
    int mousey = 0;
    bool mouseButtons[3] = {};
    int mouseDeltaX = 0;
    int mouseDeltaY = 0;
    bool mouseLook = false;
    bool rawReady = false;
    RECT lookBounds{};
    bool hasPrevMouse = false;
    bool quit = false;

    Window() = default;
    ~Window();

    bool create(int window_width, int window_height, std::string window_name, int window_x = 120, int window_y = 80);
    void processMessages();
    void updateMouse(int x, int y);
    void resetMouseDelta();
    void releaseLook();
    void syncLook();
    void readMouse(const RAWMOUSE& mouse);
    bool isKeyDown(int vk) const { return vk >= 0 && vk < 256 && keys[vk]; }
};

// Global window pointer
// 全局窗口指针

extern Window* window;