
#include "Core/Window.h"
#include <cstring>

Window* window = nullptr;

// Win32 window procedure
// 处理 Win32 窗口消息
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (!window) return DefWindowProcA(hwnd, msg, wp, lp);
    switch (msg)
    {
    case WM_DESTROY: window->quit = true; PostQuitMessage(0); return 0;
    case WM_CLOSE:   window->quit = true; DestroyWindow(hwnd); return 0;
    case WM_KEYDOWN: if (wp < 256) window->keys[(unsigned int)wp] = true; return 0;
    case WM_KEYUP:   if (wp < 256) window->keys[(unsigned int)wp] = false; return 0;
    case WM_KILLFOCUS:
        std::memset(window->keys, 0, sizeof(window->keys));
        std::memset(window->mouseButtons, 0, sizeof(window->mouseButtons));
        window->hasPrevMouse = false;
        return 0;
    case WM_LBUTTONDOWN: window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); window->mouseButtons[0] = true;  return 0;
    case WM_LBUTTONUP:   window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); window->mouseButtons[0] = false; return 0;
    case WM_RBUTTONDOWN: window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); window->mouseButtons[1] = true;  return 0;
    case WM_RBUTTONUP:   window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); window->mouseButtons[1] = false; return 0;
    case WM_MBUTTONDOWN: window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); window->mouseButtons[2] = true;  return 0;
    case WM_MBUTTONUP:   window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); window->mouseButtons[2] = false; return 0;
    case WM_MOUSEMOVE:   window->updateMouse(WINDOW_GET_X_LPARAM(lp), WINDOW_GET_Y_LPARAM(lp)); return 0;
    default: return DefWindowProcA(hwnd, msg, wp, lp);
    }
}
// Register window class and create the window 
// 注册窗口类，创建窗口
Window::~Window()
{
    if (hwnd) { DestroyWindow(hwnd); hwnd = nullptr; }
    if (window == this) window = nullptr;
}

bool Window::create(int w, int h, std::string title, int x, int y)
{
    hinstance = GetModuleHandleA(NULL);
    name = title;
    width = w;
    height = h;

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hinstance;
    wc.hIcon = LoadIcon(NULL, IDI_WINLOGO);
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = name.c_str();
    RegisterClassExA(&wc);

    DWORD style = (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX)) | WS_VISIBLE;
    RECT wr = { 0, 0, width, height };
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_APPWINDOW);

    window = this;
    hwnd = CreateWindowExA(WS_EX_APPWINDOW, name.c_str(), name.c_str(), style,
        x, y, wr.right - wr.left, wr.bottom - wr.top, NULL, NULL, hinstance, this);
    return hwnd != nullptr;
}

// Drain pending Win32 messages 
// 清空Win32信息
void Window::processMessages()
{
    MSG msg = {};
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
    {
        if (msg.message == WM_QUIT) { quit = true; break; }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}


// Update mouse position 
// 更新鼠标位置

void Window::updateMouse(int x, int y)
{
    if (hasPrevMouse)
    {
        mouseDeltaX += x - mousex;
        mouseDeltaY += y - mousey;
    }
    mousex = x;
    mousey = y;
    hasPrevMouse = true;
}

void Window::resetMouseDelta()
{
    mouseDeltaX = 0;
    mouseDeltaY = 0;
}
