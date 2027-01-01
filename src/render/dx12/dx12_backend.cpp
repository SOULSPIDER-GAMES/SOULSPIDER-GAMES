#include "dx12_backend.h"
#include "../../core/log.h"
#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx12.h>

// Dear ImGui keeps this backend callback declaration out of the public header
// for some Win32 compiler configurations.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
#pragma comment(lib,"d3d12.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
namespace
{
EngineImpl *g_engine = nullptr;
bool g_imguiInitialized = false;

void SetGameCursorCapture(bool capture)
{
    if (!g_engine || !g_engine->hwnd ||
        g_engine->cursorCaptured == capture)
        return;

    g_engine->cursorCaptured = capture;
    if (capture)
    {
        while (ShowCursor(FALSE) >= 0) {}
        RECT rect = {};
        GetClientRect(g_engine->hwnd, &rect);
        MapWindowPoints(g_engine->hwnd, nullptr,
                        reinterpret_cast<POINT *>(&rect), 2);
        ClipCursor(&rect);
    }
    else
    {
        ClipCursor(nullptr);
        while (ShowCursor(TRUE) < 0) {}
    }
}

void ApplyDpiScale(float scale)
{
    if (!g_engine || scale <= 0.0f)
        return;

    const float previousScale = g_engine->dpiScale;
    if (previousScale > 0.0f && scale != previousScale && g_imguiInitialized)
    {
        ImGui::GetStyle().ScaleAllSizes(scale / previousScale);
        ImGui::GetIO().FontGlobalScale = scale;
    }
    g_engine->dpiScale = scale;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_DPICHANGED)
    {
        ApplyDpiScale(static_cast<float>(HIWORD(wp)) / 96.0f);
        const RECT *suggested = reinterpret_cast<const RECT *>(lp);
        if (suggested)
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
    }

    if (g_imguiInitialized &&
        ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp))
        return 1;

    if (msg == WM_KEYDOWN && wp == VK_ESCAPE && !(lp & (1LL << 30)))
    {
        g_engine->TogglePause();
        return 0;
    }

    if (msg == WM_CLOSE)
    {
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

void EngineImpl::SetCursorCaptured(bool capture)
{
    if (cursorCaptured != capture)
    {
        firstMouse = true;
        SetGameCursorCapture(capture);
    }
}

void EngineImpl::TogglePause()
{
    paused = !paused;
    firstMouse = true;
    timeStep.Initialize();
    SetCursorCaptured(!paused && editorPlaying);
    if (!paused)
    {
        showSettings = false;
        showMainMenuNotice = false;
    }
}

void EngineImpl::InitWindow()
{
    g_engine = this;

    // Prevent Windows from virtualizing pointer coordinates on high-DPI screens.
    HMODULE user32 = GetModuleHandleA("user32.dll");
    using SetDpiAwarenessFn = BOOL (WINAPI *)(HANDLE);
    auto setDpiAwareness = reinterpret_cast<SetDpiAwarenessFn>(
        GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (setDpiAwareness)
        setDpiAwareness(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
    else
        SetProcessDPIAware();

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

    using GetDpiForWindowFn = UINT (WINAPI *)(HWND);
    auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
        GetProcAddress(user32, "GetDpiForWindow"));
    if (getDpiForWindow)
        dpiScale = static_cast<float>(getDpiForWindow(hwnd)) / 96.0f;

    // Editor starts with a visible, unrestricted pointer.
    SetGameCursorCapture(false);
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

void EngineImpl::InitImGui()
{
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = 1;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

    if (FAILED(device->CreateDescriptorHeap(
            &heapDesc, IID_PPV_ARGS(&imguiSrvHeap))))
    {
        Logger::Error("[ImGui] Failed to create shader-visible descriptor heap");
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    // Segoe UI gives the editor a native Windows UI typeface. Fall back to
    // ImGui's bundled default when the system font is unavailable.
    if (!io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.0f))
        io.Fonts->AddFontDefault();
    io.FontGlobalScale = dpiScale;

    ImGui::StyleColorsDark();
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding = 12.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 7.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 7.0f;
    style.WindowBorderSize = 0.0f;
    style.FrameBorderSize = 0.0f;
    style.ItemSpacing = ImVec2(10.0f, 12.0f);
    style.WindowPadding = ImVec2(24.0f, 24.0f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.060f, 0.090f, 0.98f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.35f, 0.22f, 0.75f, 0.55f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.25f, 0.16f, 0.52f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.38f, 0.25f, 0.72f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.48f, 0.32f, 0.82f, 1.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.12f, 0.18f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(0.72f, 0.56f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.58f, 0.40f, 0.95f, 1.0f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.72f, 0.56f, 1.0f, 1.0f);
    style.ScaleAllSizes(dpiScale);

    D3D12_CPU_DESCRIPTOR_HANDLE cpu = imguiSrvHeap->GetCPUDescriptorHandleForHeapStart();
    D3D12_GPU_DESCRIPTOR_HANDLE gpu = imguiSrvHeap->GetGPUDescriptorHandleForHeapStart();

    if (!ImGui_ImplWin32_Init(hwnd) ||
        !ImGui_ImplDX12_Init(device, FRAME_COUNT, DXGI_FORMAT_R8G8B8A8_UNORM,
                             imguiSrvHeap, cpu, gpu))
    {
        Logger::Error("[ImGui] Backend initialization failed");
        ImGui::DestroyContext();
        imguiSrvHeap->Release();
        imguiSrvHeap = nullptr;
        return;
    }

    g_imguiInitialized = true;
    Logger::Info("[ImGui] Dear ImGui + Win32 + DirectX 12 ready");
}

void EngineImpl::ShutdownImGui()
{
    if (g_imguiInitialized)
    {
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_imguiInitialized = false;
    }

    if (imguiSrvHeap)
    {
        imguiSrvHeap->Release();
        imguiSrvHeap = nullptr;
    }
}
