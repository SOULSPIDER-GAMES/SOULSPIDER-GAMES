#include "dx12_backend.h"
#include "../../core/log.h"
#pragma comment(lib,"d3d12.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
namespace
{
constexpr int ID_PAUSE_RESUME = 1001;
constexpr int ID_PAUSE_SETTINGS = 1002;
constexpr int ID_PAUSE_MAIN_MENU = 1003;
constexpr int ID_PAUSE_QUIT = 1004;

constexpr const char *PAUSE_MENU_CLASS = "SoulSpiderCorePauseMenu";

EngineImpl *g_engine = nullptr;
HWND g_pauseMenu = nullptr;
HBRUSH g_pauseMenuBrush = CreateSolidBrush(RGB(25, 27, 39));

void SetGameCursorCapture(bool capture)
{
    if (!g_engine || !g_engine->hwnd)
        return;

    ShowCursor(capture ? FALSE : TRUE);
    if (!capture)
    {
        ClipCursor(nullptr);
        return;
    }

    RECT rect = {};
    GetClientRect(g_engine->hwnd, &rect);
    MapWindowPoints(g_engine->hwnd, nullptr,
                    reinterpret_cast<POINT *>(&rect), 2);
    ClipCursor(&rect);
}

void ResumeFromPause(HWND menu)
{
    HWND engineWindow = g_engine ? g_engine->hwnd : nullptr;

    if (g_engine)
    {
        g_engine->paused = false;
        g_engine->firstMouse = true;
        g_engine->timeStep.Initialize();
    }

    if (menu && IsWindow(menu))
        DestroyWindow(menu);
    g_pauseMenu = nullptr;

    if (g_engine && engineWindow)
    {
        EnableWindow(engineWindow, TRUE);
        SetGameCursorCapture(true);
        SetForegroundWindow(engineWindow);
    }
}

LRESULT CALLBACK PauseMenuProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        CreateWindowEx(0, "STATIC", "SOULSPIDER CORE",
                       WS_CHILD | WS_VISIBLE | SS_CENTER,
                       30, 28, 340, 32, hwnd, nullptr,
                       GetModuleHandle(nullptr), nullptr);
        CreateWindowEx(0, "STATIC", "GAME PAUSED",
                       WS_CHILD | WS_VISIBLE | SS_CENTER,
                       30, 65, 340, 28, hwnd, nullptr,
                       GetModuleHandle(nullptr), nullptr);

        CreateWindowEx(0, "BUTTON", "Resume",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       100, 115, 200, 38, hwnd,
                       reinterpret_cast<HMENU>(ID_PAUSE_RESUME),
                       GetModuleHandle(nullptr), nullptr);
        CreateWindowEx(0, "BUTTON", "Settings",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       100, 163, 200, 38, hwnd,
                       reinterpret_cast<HMENU>(ID_PAUSE_SETTINGS),
                       GetModuleHandle(nullptr), nullptr);
        CreateWindowEx(0, "BUTTON", "Main Menu",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       100, 211, 200, 38, hwnd,
                       reinterpret_cast<HMENU>(ID_PAUSE_MAIN_MENU),
                       GetModuleHandle(nullptr), nullptr);
        CreateWindowEx(0, "BUTTON", "Quit Game",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       100, 259, 200, 38, hwnd,
                       reinterpret_cast<HMENU>(ID_PAUSE_QUIT),
                       GetModuleHandle(nullptr), nullptr);
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wp))
        {
        case ID_PAUSE_RESUME:
            ResumeFromPause(hwnd);
            return 0;
        case ID_PAUSE_SETTINGS:
            MessageBox(hwnd, "Settings menu is not implemented yet.",
                       "SoulSpiderCore", MB_OK | MB_ICONINFORMATION);
            return 0;
        case ID_PAUSE_MAIN_MENU:
            MessageBox(hwnd, "Main Menu is not implemented yet.",
                       "SoulSpiderCore", MB_OK | MB_ICONINFORMATION);
            return 0;
        case ID_PAUSE_QUIT:
        {
            HWND engineWindow = g_engine ? g_engine->hwnd : nullptr;
            ResumeFromPause(hwnd);
            if (engineWindow)
                PostMessage(engineWindow, WM_CLOSE, 0, 0);
            return 0;
        }
        }
        break;

    case WM_KEYDOWN:
        if (wp == VK_ESCAPE)
        {
            ResumeFromPause(hwnd);
            return 0;
        }
        break;

    case WM_CTLCOLORSTATIC:
    {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetTextColor(dc, RGB(240, 242, 248));
        SetBkMode(dc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(g_pauseMenuBrush);
    }

    case WM_ERASEBKGND:
    {
        RECT rect = {};
        GetClientRect(hwnd, &rect);
        FillRect(reinterpret_cast<HDC>(wp), &rect, g_pauseMenuBrush);
        return 1;
    }

    case WM_CLOSE:
        ResumeFromPause(hwnd);
        return 0;

    case WM_DESTROY:
        if (g_pauseMenu == hwnd)
            g_pauseMenu = nullptr;
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

void OpenPauseMenu()
{
    if (!g_engine || g_engine->paused || g_pauseMenu)
        return;

    g_engine->paused = true;
    SetGameCursorCapture(false);

    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PauseMenuProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = g_pauseMenuBrush;
    wc.lpszClassName = PAUSE_MENU_CLASS;

    if (!RegisterClassEx(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        g_engine->paused = false;
        SetGameCursorCapture(true);
        return;
    }

    RECT ownerRect = {};
    GetWindowRect(g_engine->hwnd, &ownerRect);
    const int width = 400;
    const int height = 350;
    const int x = ownerRect.left + ((ownerRect.right - ownerRect.left) - width) / 2;
    const int y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - height) / 2;

    EnableWindow(g_engine->hwnd, FALSE);
    g_pauseMenu = CreateWindowEx(
        WS_EX_TOPMOST, PAUSE_MENU_CLASS, "SoulSpiderCore - Paused",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, width, height, g_engine->hwnd, nullptr,
        GetModuleHandle(nullptr), nullptr);

    if (!g_pauseMenu)
    {
        EnableWindow(g_engine->hwnd, TRUE);
        g_engine->paused = false;
        SetGameCursorCapture(true);
        return;
    }

    ShowWindow(g_pauseMenu, SW_SHOW);
    UpdateWindow(g_pauseMenu);
    SetForegroundWindow(g_pauseMenu);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE)
    {
        OpenPauseMenu();
        return 0;
    }

    if (msg == WM_CLOSE)
    {
        if (g_pauseMenu)
            DestroyWindow(g_pauseMenu);
        DestroyWindow(hwnd);
        return 0;
    }

    if (msg == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}
}
void EngineImpl::InitWindow()
{
    g_engine = this;
    hInstance = GetModuleHandle(nullptr);
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "SoulSpiderCore";
    RegisterClassEx(&wc);
    hwnd = CreateWindowEx(0, "SoulSpiderCore",
                          "SoulSpiderCore - DX12",
                          WS_OVERLAPPEDWINDOW, 100, 100, WIDTH, HEIGHT,
                          nullptr, nullptr, hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOW);
    ShowCursor(FALSE);
    RECT rect;
    GetClientRect(hwnd, &rect);
    MapWindowPoints(hwnd, nullptr, (POINT *)&rect, 2);
    ClipCursor(&rect);
}
void EngineImpl::InitDX12()
{
    IDXGIFactory4 *factory = nullptr;
    CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0,
                      IID_PPV_ARGS(&device));

    D3D12_COMMAND_QUEUE_DESC qd = {};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    device->CreateCommandQueue(&qd, IID_PPV_ARGS(&commandQueue));

    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.BufferCount = FRAME_COUNT;
    sd.Width = WIDTH;
    sd.Height = HEIGHT;
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.SampleDesc.Count = 1;
    IDXGISwapChain1 *sc1 = nullptr;
    factory->CreateSwapChainForHwnd(commandQueue, hwnd,
                                    &sd, nullptr, nullptr, &sc1);
    sc1->QueryInterface(IID_PPV_ARGS(&swapChain));
    frameIndex = swapChain->GetCurrentBackBufferIndex();

    // RTV heap
    D3D12_DESCRIPTOR_HEAP_DESC rd = {};
    rd.NumDescriptors = FRAME_COUNT;
    rd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    device->CreateDescriptorHeap(&rd, IID_PPV_ARGS(&rtvHeap));
    rtvDescSize = device->GetDescriptorHandleIncrementSize(
        D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle =
        rtvHeap->GetCPUDescriptorHandleForHeapStart();
    for (int i = 0; i < FRAME_COUNT; i++)
    {
        swapChain->GetBuffer(i, IID_PPV_ARGS(&renderTargets[i]));
        device->CreateRenderTargetView(
            renderTargets[i], nullptr, rtvHandle);
        rtvHandle.ptr += rtvDescSize;
    }

    // DSV heap
    D3D12_DESCRIPTOR_HEAP_DESC dd = {};
    dd.NumDescriptors = 1;
    dd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    device->CreateDescriptorHeap(&dd, IID_PPV_ARGS(&dsvHeap));

    device->CreateCommandAllocator(
        D3D12_COMMAND_LIST_TYPE_DIRECT,
        IID_PPV_ARGS(&commandAllocator));
    device->CreateCommandList(0,
                              D3D12_COMMAND_LIST_TYPE_DIRECT,
                              commandAllocator, nullptr,
                              IID_PPV_ARGS(&commandList));
    commandList->Close();

    device->CreateFence(0, D3D12_FENCE_FLAG_NONE,
                        IID_PPV_ARGS(&fence));
    fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    Logger::Info("[DX12] Device ready");
}
