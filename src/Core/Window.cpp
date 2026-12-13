
#include "Core/Window.h"
#include <cstring>

Window* window = nullptr;


void Window::releaseLook()
{
    resetMouseDelta();
    if (!mouseLook) return;

    mouseLook = false;

    RECT current{};

    if (!GetClipCursor(&current) ||
        EqualRect(&current, &lookBounds))
        ClipCursor(nullptr);

    SetCursor(LoadCursor(nullptr, IDC_ARROW));
}


void Window::syncLook()
{
    if (!rawReady || quit || keys[VK_ESCAPE] || !hwnd ||
        GetForegroundWindow() != hwnd ||
        GetFocus() != hwnd ||
        !IsWindowVisible(hwnd) || IsIconic(hwnd))
    {
        releaseLook();
        return;
    }

    if (mouseLook) return;

    RECT client{};

    if (!GetClientRect(hwnd, &client) ||
        IsRectEmpty(&client))
        return;

    POINT mid{
        (client.left + client.right) / 2,
        (client.top + client.bottom) / 2
    };

    if (!ClientToScreen(hwnd, &mid)) return;

    RECT pin{
        mid.x, mid.y,
        mid.x + 1, mid.y + 1
    };

    if (!ClipCursor(&pin)) return;

    if (!GetClipCursor(&lookBounds))
        lookBounds = pin;

    resetMouseDelta();
    mouseLook = true;

    SetCursor(nullptr);
}

void Window::readMouse(const RAWMOUSE& mouse)
{
    if (!mouseLook ||
        (mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
        return;

    mouseDeltaX += mouse.lLastX;
    mouseDeltaY += mouse.lLastY;
}
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (!window) return DefWindowProcA(hwnd, msg, wp, lp);
    switch (msg)
    {
        // Handle mouse activation
        // 处理鼠标激活
    case WM_MOUSEACTIVATE:
        if (LOWORD(lp) == HTCLIENT)
            return MA_ACTIVATEANDEAT;

        return DefWindowProcA(hwnd, msg, wp, lp);

    case WM_SETCURSOR:
        if (window->mouseLook &&
            LOWORD(lp) == HTCLIENT)
        {
            SetCursor(nullptr);
            return TRUE;
        }

        return DefWindowProcA(hwnd, msg, wp, lp);

        // Read foreground mouse packets
        // 读取前台鼠标数据包
    case WM_INPUT:
        if (window->mouseLook &&
            GET_RAWINPUT_CODE_WPARAM(wp) == RIM_INPUT)
        {
            RAWINPUT raw{};

            UINT size = sizeof(raw);

            UINT n = GetRawInputData(
                reinterpret_cast<HRAWINPUT>(lp),
                RID_INPUT,
                &raw,
                &size,
                sizeof(RAWINPUTHEADER));

            if (n != static_cast<UINT>(-1) &&
                n >= sizeof(RAWINPUTHEADER) +
                sizeof(RAWMOUSE) &&
                raw.header.dwType == RIM_TYPEMOUSE)
            {
                window->readMouse(raw.data.mouse);
            }
        }

        return DefWindowProcA(hwnd, msg, wp, lp);

        // Release the cursor on window changes
        // 窗口状态改变时释放光标
    case WM_ACTIVATEAPP:
        if (!wp)
            window->releaseLook();

        return DefWindowProcA(hwnd, msg, wp, lp);

    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
    case WM_MOVE:
    case WM_SIZE:
    case WM_CANCELMODE:
        window->releaseLook();

        return DefWindowProcA(hwnd, msg, wp, lp);

    case WM_KILLFOCUS:
        std::memset(
            window->keys,
            0,
            sizeof(window->keys));

        std::memset(
            window->mouseButtons,
            0,
            sizeof(window->mouseButtons));

        window->releaseLook();
        return 0;

        // Handle keyboard input and shutdown
        // 处理键盘输入与窗口关闭
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE)
        {
            window->quit = true;
            window->releaseLook();
        }

        if (wp < 256)
            window->keys[wp] = true;

        return 0;

    case WM_KEYUP:
        if (wp < 256)
            window->keys[wp] = false;

        return 0;

    case WM_CLOSE:
        window->quit = true;
        window->releaseLook();

        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        window->quit = true;
        window->releaseLook();
        window->hwnd = nullptr;

        PostQuitMessage(0);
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
    // Release the cursor before window teardown
    // 销毁窗口前释放光标
    releaseLook();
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
    // Register the mouse
    // 注册鼠标
    if (!hwnd) return false;

    RAWINPUTDEVICE mouse{
        0x01,
        0x02,
        0,
        hwnd
    };

    rawReady = RegisterRawInputDevices(
        &mouse,
        1,
        sizeof(mouse)) != FALSE;

    if (!rawReady)
    {
        MessageBoxA(
            hwnd,
            "Could not register the mouse.",
            "Mouse input",
            MB_OK | MB_ICONERROR);

        return false;
    }

    return true;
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

    syncLook();
}


// Update mouse position 
// 更新鼠标位置

void Window::updateMouse(int x, int y)
{

    mousex = x;
    mousey = y;
}

void Window::resetMouseDelta()
{
    mouseDeltaX = 0;
    mouseDeltaY = 0;
}
