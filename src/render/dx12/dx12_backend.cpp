#include "dx12_backend.h"
#include "../../core/log.h"
#pragma comment(lib,"d3d12.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    // Escape is intentionally ignored; it must not terminate the engine.
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE)
        return 0;

    if (msg == WM_DESTROY || msg == WM_CLOSE)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
void EngineImpl::InitWindow()
{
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
