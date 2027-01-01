#include "Engine.h"
#include "Logger.h"
#include <cstring>
#include <glm/gtc/type_ptr.hpp>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

// -------------------------------------------------------
// SHADERS
// One shader handles both scene objects and skybox
// isSkybox flag switches between lighting and flat color
// -------------------------------------------------------
const char *shaderSource = R"(
cbuffer SceneConstants : register(b0) {
    float4x4 mvp;
    float4x4 model;
    float4   lightDir;
    float4   lightColor;
    float4   ambient;
    int      isSkybox;
    float3   pad;
};

struct VSInput {
    float3 position : POSITION;
    float3 normal   : NORMAL;
    float3 color    : COLOR;
};

struct PSInput {
    float4 position : SV_POSITION;
    float3 normal   : NORMAL;
    float3 color    : COLOR;
    float3 worldPos : TEXCOORD0;
};

PSInput VSMain(VSInput input) {
    PSInput output;
    output.position = mul(float4(input.position, 1.0f), mvp);
    output.normal   = mul(float4(input.normal, 0.0f), model).xyz;
    output.color    = input.color;
    output.worldPos = mul(float4(input.position, 1.0f), model).xyz;
    return output;
}

float4 PSMain(PSInput input) : SV_TARGET {
    if (isSkybox) {
        return float4(input.color, 1.0f);
    }

    // Diffuse lighting
    float3 norm    = normalize(input.normal);
    float3 light   = normalize(-lightDir.xyz);
    float  diff    = max(dot(norm, light), 0.0f);
    float3 diffuse = diff * lightColor.xyz;
    float3 ambCol  = ambient.xyz;

    float3 finalColor = (ambCol + diffuse) * input.color;
    return float4(finalColor, 1.0f);
}
)";

// -------------------------------------------------------
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg,
                            WPARAM wp, LPARAM lp)
{
    if (msg == WM_DESTROY || msg == WM_CLOSE)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// -------------------------------------------------------
bool Engine::UploadBuffer(const void *data, UINT size,
                          ID3D12Resource **buffer)
{
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    HRESULT hr = device->CreateCommittedResource(
        &hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr, IID_PPV_ARGS(buffer));
    if (FAILED(hr))
        return false;
    void *mapped = nullptr;
    (*buffer)->Map(0, nullptr, &mapped);
    memcpy(mapped, data, size);
    (*buffer)->Unmap(0, nullptr);
    return true;
}

// -------------------------------------------------------
void Engine::Init()
{
    Logger::Initialize("logs/SoulSpiderCore.log");
    InitWindow();
    InitDX12();
    InitDepthBuffer();
    InitShaders();
    InitCubeGeometry();
    InitSkyboxGeometry();
    InitConstantBuffer();
    physics.Init();
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&lastTime);
    Logger::Info("[SoulSpiderCore] Ready!");
    Logger::Info("[Controls] WASD=move  QE=up/down  Mouse=look  ESC=quit");
}

// -------------------------------------------------------
void Engine::InitWindow()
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

// -------------------------------------------------------
void Engine::InitDX12()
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

// -------------------------------------------------------
void Engine::InitDepthBuffer()
{
    D3D12_RESOURCE_DESC dd = {};
    dd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    dd.Width = WIDTH;
    dd.Height = HEIGHT;
    dd.DepthOrArraySize = 1;
    dd.MipLevels = 1;
    dd.Format = DXGI_FORMAT_D32_FLOAT;
    dd.SampleDesc.Count = 1;
    dd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE cv = {};
    cv.Format = DXGI_FORMAT_D32_FLOAT;
    cv.DepthStencil.Depth = 1.0f;
    cv.DepthStencil.Stencil = 0;

    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;

    device->CreateCommittedResource(
        &hp, D3D12_HEAP_FLAG_NONE, &dd,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        &cv, IID_PPV_ARGS(&depthBuffer));

    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;

    device->CreateDepthStencilView(depthBuffer, &dsvDesc,
                                   dsvHeap->GetCPUDescriptorHandleForHeapStart());

    Logger::Info("[DX12] Depth buffer ready");
}

// -------------------------------------------------------
void Engine::InitShaders()
{
    // Root signature — one CBV
    D3D12_ROOT_PARAMETER rp = {};
    rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rp.Descriptor.ShaderRegister = 0;
    rp.Descriptor.RegisterSpace = 0;
    rp.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rsd = {};
    rsd.NumParameters = 1;
    rsd.pParameters = &rp;
    rsd.Flags =
        D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob *rsBlob = nullptr, *rsErr = nullptr;
    D3D12SerializeRootSignature(&rsd,
                                D3D_ROOT_SIGNATURE_VERSION_1, &rsBlob, &rsErr);
    device->CreateRootSignature(0,
                                rsBlob->GetBufferPointer(),
                                rsBlob->GetBufferSize(),
                                IID_PPV_ARGS(&rootSignature));

    // Compile shaders
    ID3DBlob *vs = nullptr, *ps = nullptr, *err = nullptr;
    D3DCompile(shaderSource, strlen(shaderSource),
               nullptr, nullptr, nullptr,
               "VSMain", "vs_5_0", 0, 0, &vs, &err);
    if (err)
    {
        Logger::Error(std::string("[Shader Error] ") +
                      static_cast<const char *>(err->GetBufferPointer()));
        err->Release();
    }
    D3DCompile(shaderSource, strlen(shaderSource),
               nullptr, nullptr, nullptr,
               "PSMain", "ps_5_0", 0, 0, &ps, &err);

    D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,
         0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT,
         0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT,
         0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };

    // Depth stencil state
    D3D12_DEPTH_STENCIL_DESC dsd = {};
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D12_COMPARISON_FUNC_LESS;

    // Scene PSO (with depth)
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = {};
    pd.pRootSignature = rootSignature;
    pd.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
    pd.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
    pd.InputLayout = {layout, 3};
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pd.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pd.NumRenderTargets = 1;
    pd.SampleDesc.Count = 1;
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
    pd.RasterizerState.DepthClipEnable = TRUE;
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask =
        D3D12_COLOR_WRITE_ENABLE_ALL;
    pd.DepthStencilState = dsd;
    device->CreateGraphicsPipelineState(&pd,
                                        IID_PPV_ARGS(&pipelineState));

    // Skybox PSO (depth test but no depth write)
    dsd.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    pd.DepthStencilState = dsd;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_FRONT;
    device->CreateGraphicsPipelineState(&pd,
                                        IID_PPV_ARGS(&skyboxPSO));

    Logger::Info("[DX12] Shaders ready");
}

// -------------------------------------------------------
void Engine::InitCubeGeometry()
{
    // position(3) + normal(3) + color(3) = 9 floats per vertex
    float v[] = {
        // Front face  normal 0,0,-1  orange
        -0.5f,
        -0.5f,
        -0.5f,
        0,
        0,
        -1,
        1.0f,
        0.5f,
        0.1f,
        0.5f,
        -0.5f,
        -0.5f,
        0,
        0,
        -1,
        1.0f,
        0.5f,
        0.1f,
        0.5f,
        0.5f,
        -0.5f,
        0,
        0,
        -1,
        1.0f,
        0.5f,
        0.1f,
        -0.5f,
        0.5f,
        -0.5f,
        0,
        0,
        -1,
        1.0f,
        0.5f,
        0.1f,
        // Back face   normal 0,0,1   blue
        -0.5f,
        -0.5f,
        0.5f,
        0,
        0,
        1,
        0.1f,
        0.5f,
        1.0f,
        0.5f,
        -0.5f,
        0.5f,
        0,
        0,
        1,
        0.1f,
        0.5f,
        1.0f,
        0.5f,
        0.5f,
        0.5f,
        0,
        0,
        1,
        0.1f,
        0.5f,
        1.0f,
        -0.5f,
        0.5f,
        0.5f,
        0,
        0,
        1,
        0.1f,
        0.5f,
        1.0f,
        // Left face   normal -1,0,0  green
        -0.5f,
        -0.5f,
        -0.5f,
        -1,
        0,
        0,
        0.1f,
        1.0f,
        0.3f,
        -0.5f,
        0.5f,
        -0.5f,
        -1,
        0,
        0,
        0.1f,
        1.0f,
        0.3f,
        -0.5f,
        0.5f,
        0.5f,
        -1,
        0,
        0,
        0.1f,
        1.0f,
        0.3f,
        -0.5f,
        -0.5f,
        0.5f,
        -1,
        0,
        0,
        0.1f,
        1.0f,
        0.3f,
        // Right face  normal 1,0,0   red
        0.5f,
        -0.5f,
        -0.5f,
        1,
        0,
        0,
        1.0f,
        0.1f,
        0.1f,
        0.5f,
        0.5f,
        -0.5f,
        1,
        0,
        0,
        1.0f,
        0.1f,
        0.1f,
        0.5f,
        0.5f,
        0.5f,
        1,
        0,
        0,
        1.0f,
        0.1f,
        0.1f,
        0.5f,
        -0.5f,
        0.5f,
        1,
        0,
        0,
        1.0f,
        0.1f,
        0.1f,
        // Top face    normal 0,1,0   white
        -0.5f,
        0.5f,
        -0.5f,
        0,
        1,
        0,
        1.0f,
        1.0f,
        1.0f,
        0.5f,
        0.5f,
        -0.5f,
        0,
        1,
        0,
        1.0f,
        1.0f,
        1.0f,
        0.5f,
        0.5f,
        0.5f,
        0,
        1,
        0,
        1.0f,
        1.0f,
        1.0f,
        -0.5f,
        0.5f,
        0.5f,
        0,
        1,
        0,
        1.0f,
        1.0f,
        1.0f,
        // Bottom face normal 0,-1,0  gray
        -0.5f,
        -0.5f,
        -0.5f,
        0,
        -1,
        0,
        0.4f,
        0.4f,
        0.4f,
        0.5f,
        -0.5f,
        -0.5f,
        0,
        -1,
        0,
        0.4f,
        0.4f,
        0.4f,
        0.5f,
        -0.5f,
        0.5f,
        0,
        -1,
        0,
        0.4f,
        0.4f,
        0.4f,
        -0.5f,
        -0.5f,
        0.5f,
        0,
        -1,
        0,
        0.4f,
        0.4f,
        0.4f,
    };

    UINT16 idx[] = {
        0,
        1,
        2,
        0,
        2,
        3, // front
        4,
        6,
        5,
        4,
        7,
        6, // back
        8,
        9,
        10,
        8,
        10,
        11, // left
        12,
        14,
        13,
        12,
        15,
        14, // right
        16,
        17,
        18,
        16,
        18,
        19, // top
        20,
        22,
        21,
        20,
        23,
        22, // bottom
    };

    UploadBuffer(v, sizeof(v), &cubeVB);
    UploadBuffer(idx, sizeof(idx), &cubeIB);

    cubeVBView.BufferLocation = cubeVB->GetGPUVirtualAddress();
    cubeVBView.StrideInBytes = 9 * sizeof(float);
    cubeVBView.SizeInBytes = sizeof(v);

    cubeIBView.BufferLocation = cubeIB->GetGPUVirtualAddress();
    cubeIBView.Format = DXGI_FORMAT_R16_UINT;
    cubeIBView.SizeInBytes = sizeof(idx);

    Logger::Info("[Engine] Cube ready");
}

// -------------------------------------------------------
void Engine::InitSkyboxGeometry()
{
    // Large cube — camera always inside it
    // Each face gets a gradient sky color
    float s = 500.0f;
    float v[] = {
        // Top face — light blue sky
        -s,
        s,
        -s,
        0,
        -1,
        0,
        0.4f,
        0.7f,
        1.0f,
        s,
        s,
        -s,
        0,
        -1,
        0,
        0.4f,
        0.7f,
        1.0f,
        s,
        s,
        s,
        0,
        -1,
        0,
        0.5f,
        0.8f,
        1.0f,
        -s,
        s,
        s,
        0,
        -1,
        0,
        0.5f,
        0.8f,
        1.0f,
        // Bottom face — dark horizon
        -s,
        -s,
        -s,
        0,
        1,
        0,
        0.6f,
        0.5f,
        0.4f,
        s,
        -s,
        -s,
        0,
        1,
        0,
        0.6f,
        0.5f,
        0.4f,
        s,
        -s,
        s,
        0,
        1,
        0,
        0.6f,
        0.5f,
        0.4f,
        -s,
        -s,
        s,
        0,
        1,
        0,
        0.6f,
        0.5f,
        0.4f,
        // Front
        -s,
        -s,
        -s,
        0,
        0,
        1,
        0.45f,
        0.65f,
        0.95f,
        s,
        -s,
        -s,
        0,
        0,
        1,
        0.45f,
        0.65f,
        0.95f,
        s,
        s,
        -s,
        0,
        0,
        1,
        0.4f,
        0.7f,
        1.0f,
        -s,
        s,
        -s,
        0,
        0,
        1,
        0.4f,
        0.7f,
        1.0f,
        // Back
        -s,
        -s,
        s,
        0,
        0,
        -1,
        0.45f,
        0.65f,
        0.95f,
        s,
        -s,
        s,
        0,
        0,
        -1,
        0.45f,
        0.65f,
        0.95f,
        s,
        s,
        s,
        0,
        0,
        -1,
        0.4f,
        0.7f,
        1.0f,
        -s,
        s,
        s,
        0,
        0,
        -1,
        0.4f,
        0.7f,
        1.0f,
        // Left
        -s,
        -s,
        -s,
        1,
        0,
        0,
        0.45f,
        0.65f,
        0.95f,
        -s,
        -s,
        s,
        1,
        0,
        0,
        0.45f,
        0.65f,
        0.95f,
        -s,
        s,
        s,
        1,
        0,
        0,
        0.4f,
        0.7f,
        1.0f,
        -s,
        s,
        -s,
        1,
        0,
        0,
        0.4f,
        0.7f,
        1.0f,
        // Right
        s,
        -s,
        -s,
        -1,
        0,
        0,
        0.45f,
        0.65f,
        0.95f,
        s,
        -s,
        s,
        -1,
        0,
        0,
        0.45f,
        0.65f,
        0.95f,
        s,
        s,
        s,
        -1,
        0,
        0,
        0.4f,
        0.7f,
        1.0f,
        s,
        s,
        -s,
        -1,
        0,
        0,
        0.4f,
        0.7f,
        1.0f,
    };

    UINT16 idx[] = {
        0,
        2,
        1,
        0,
        3,
        2,
        4,
        5,
        6,
        4,
        6,
        7,
        8,
        9,
        10,
        8,
        10,
        11,
        12,
        14,
        13,
        12,
        15,
        14,
        16,
        17,
        18,
        16,
        18,
        19,
        20,
        22,
        21,
        20,
        23,
        22,
    };

    UploadBuffer(v, sizeof(v), &skyVB);
    UploadBuffer(idx, sizeof(idx), &skyIB);

    skyVBView.BufferLocation = skyVB->GetGPUVirtualAddress();
    skyVBView.StrideInBytes = 9 * sizeof(float);
    skyVBView.SizeInBytes = sizeof(v);

    skyIBView.BufferLocation = skyIB->GetGPUVirtualAddress();
    skyIBView.Format = DXGI_FORMAT_R16_UINT;
    skyIBView.SizeInBytes = sizeof(idx);

    Logger::Info("[Engine] Skybox ready");
}

// -------------------------------------------------------
void Engine::InitConstantBuffer()
{
    UINT size = (sizeof(SceneConstants) + 255) & ~255;
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE,
                                    &rd, D3D12_RESOURCE_STATE_GENERIC_READ,
                                    nullptr, IID_PPV_ARGS(&constantBuffer));
    constantBuffer->Map(0, nullptr, (void **)&cbData);
}

// -------------------------------------------------------
void Engine::WaitForGPU()
{
    commandQueue->Signal(fence, ++fenceValue);
    if (fence->GetCompletedValue() < fenceValue)
    {
        fence->SetEventOnCompletion(fenceValue, fenceEvent);
        WaitForSingleObject(fenceEvent, INFINITE);
    }
}

// -------------------------------------------------------
void Engine::HandleInput(float dt)
{
    if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
    {
        running = false;
        return;
    }

    float speed = 15.0f * dt;
    glm::vec3 right = glm::normalize(
        glm::cross(cameraFront, cameraUp));

    if (GetAsyncKeyState('W') & 0x8000)
        cameraPos += speed * cameraFront;
    if (GetAsyncKeyState('S') & 0x8000)
        cameraPos -= speed * cameraFront;
    if (GetAsyncKeyState('A') & 0x8000)
        cameraPos -= speed * right;
    if (GetAsyncKeyState('D') & 0x8000)
        cameraPos += speed * right;
    if (GetAsyncKeyState('Q') & 0x8000)
        cameraPos.y -= speed;
    if (GetAsyncKeyState('E') & 0x8000)
        cameraPos.y += speed;

    // Mouse look
    POINT mp;
    GetCursorPos(&mp);
    if (firstMouse)
    {
        lastMouseX = (float)mp.x;
        lastMouseY = (float)mp.y;
        firstMouse = false;
    }
    float dx = ((float)mp.x - lastMouseX) * 0.08f;
    float dy = (lastMouseY - (float)mp.y) * 0.08f;
    yaw += dx;
    pitch = glm::clamp(pitch + dy, -89.0f, 89.0f);

    cameraFront = glm::normalize(glm::vec3(
        cos(glm::radians(yaw)) * cos(glm::radians(pitch)),
        sin(glm::radians(pitch)),
        sin(glm::radians(yaw)) * cos(glm::radians(pitch))));

    // Recenter mouse
    RECT rect;
    GetClientRect(hwnd, &rect);
    MapWindowPoints(hwnd, nullptr, (POINT *)&rect, 2);
    int cx = (rect.left + rect.right) / 2;
    int cy = (rect.top + rect.bottom) / 2;
    SetCursorPos(cx, cy);
    lastMouseX = (float)cx;
    lastMouseY = (float)cy;
}

// -------------------------------------------------------
void Engine::Update(float dt)
{
    HandleInput(dt);
    physics.Step(dt);
}

// -------------------------------------------------------
void Engine::Render()
{
    float bx = physics.GetBoxX();
    float by = physics.GetBoxY();
    float bz = physics.GetBoxZ();

    glm::mat4 view = glm::lookAt(
        cameraPos, cameraPos + cameraFront, cameraUp);
    glm::mat4 proj = glm::perspective(
        glm::radians(60.0f),
        (float)WIDTH / HEIGHT, 0.1f, 2000.0f);

    // --- Begin recording ---
    commandAllocator->Reset();
    commandList->Reset(commandAllocator, pipelineState);

    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = renderTargets[frameIndex];
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    commandList->ResourceBarrier(1, &barrier);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv =
        rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += frameIndex * rtvDescSize;
    D3D12_CPU_DESCRIPTOR_HANDLE dsv =
        dsvHeap->GetCPUDescriptorHandleForHeapStart();

    commandList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
    const float clear[] = {0.45f, 0.65f, 0.95f, 1.0f};
    commandList->ClearRenderTargetView(rtv, clear, 0, nullptr);
    commandList->ClearDepthStencilView(dsv,
                                       D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    D3D12_VIEWPORT vp = {0, 0, (float)WIDTH, (float)HEIGHT, 0, 1};
    D3D12_RECT sc = {0, 0, WIDTH, HEIGHT};
    commandList->RSSetViewports(1, &vp);
    commandList->RSSetScissorRects(1, &sc);
    commandList->SetGraphicsRootSignature(rootSignature);
    commandList->IASetPrimitiveTopology(
        D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    SceneConstants cb = {};

    // Light direction (sun from upper right)
    cb.lightDir[0] = -0.5f;
    cb.lightDir[1] = -1.0f;
    cb.lightDir[2] = 0.3f;
    cb.lightDir[3] = 0.0f;
    cb.lightColor[0] = 1.0f;
    cb.lightColor[1] = 0.95f;
    cb.lightColor[2] = 0.8f;
    cb.lightColor[3] = 1.0f;
    cb.ambient[0] = 0.2f;
    cb.ambient[1] = 0.2f;
    cb.ambient[2] = 0.25f;
    cb.ambient[3] = 1.0f;

    // ---- DRAW SKYBOX ----
    commandList->SetPipelineState(skyboxPSO);
    cb.isSkybox = 1;

    // Skybox moves with camera so it never feels far away
    glm::mat4 skyModel = glm::translate(
        glm::mat4(1.0f), cameraPos);
    glm::mat4 skyMVP = glm::transpose(proj * view * skyModel);
    memcpy(cb.mvp, glm::value_ptr(skyMVP), 64);
    memcpy(cb.model, glm::value_ptr(skyModel), 64);
    memcpy(cbData, &cb, sizeof(cb));

    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer->GetGPUVirtualAddress());
    commandList->IASetVertexBuffers(0, 1, &skyVBView);
    commandList->IASetIndexBuffer(&skyIBView);
    commandList->DrawIndexedInstanced(36, 1, 0, 0, 0);

    // ---- DRAW CUBE (lit) ----
    commandList->SetPipelineState(pipelineState);
    cb.isSkybox = 0;

    glm::mat4 cubeModel = glm::translate(
        glm::mat4(1.0f), glm::vec3(bx, by, bz));
    glm::mat4 cubeMVP = glm::transpose(proj * view * cubeModel);
    memcpy(cb.mvp, glm::value_ptr(cubeMVP), 64);
    memcpy(cb.model, glm::value_ptr(cubeModel), 64);
    memcpy(cbData, &cb, sizeof(cb));

    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer->GetGPUVirtualAddress());
    commandList->IASetVertexBuffers(0, 1, &cubeVBView);
    commandList->IASetIndexBuffer(&cubeIBView);
    commandList->DrawIndexedInstanced(36, 1, 0, 0, 0);

    // ---- DRAW GROUND PLANE (lit) ----
    glm::mat4 groundModel =
        glm::translate(
            glm::mat4(1.0f),
            glm::vec3(0.0f, -0.5f, 0.0f));

    groundModel =
        glm::scale(
            groundModel,
            glm::vec3(200.0f, 1.0f, 200.0f));
    glm::mat4 groundMVP = glm::transpose(proj * view * groundModel);
    memcpy(cb.mvp, glm::value_ptr(groundMVP), 64);
    memcpy(cb.model, glm::value_ptr(groundModel), 64);

    // Green ground color — override via tint in cb
    cb.ambient[0] = 0.15f;
    cb.ambient[1] = 0.3f;
    cb.ambient[2] = 0.1f;
    memcpy(cbData, &cb, sizeof(cb));

    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer->GetGPUVirtualAddress());
    commandList->IASetVertexBuffers(0, 1, &cubeVBView);
    commandList->IASetIndexBuffer(&cubeIBView);
    commandList->DrawIndexedInstanced(36, 1, 0, 0, 0);

    // ---- PRESENT ----
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    commandList->ResourceBarrier(1, &barrier);
    commandList->Close();

    ID3D12CommandList *lists[] = {commandList};
    commandQueue->ExecuteCommandLists(1, lists);
    swapChain->Present(1, 0);
    WaitForGPU();
    frameIndex = swapChain->GetCurrentBackBufferIndex();
}

// -------------------------------------------------------
void Engine::Run()
{
    MSG msg = {};
    double accumulator = 0.0;

    while (running)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                running = false;
        }

        if (!running)
            break;

        QueryPerformanceCounter(&currTime);
        double frameTime =
            static_cast<double>(currTime.QuadPart - lastTime.QuadPart) /
            static_cast<double>(freq.QuadPart);
        lastTime = currTime;

        // Avoid a huge simulation backlog after a debugger pause or window stall.
        if (frameTime > MAX_FRAME_DELTA)
            frameTime = MAX_FRAME_DELTA;

        accumulator += frameTime;

        int fixedSteps = 0;
        while (accumulator >= FIXED_TIMESTEP &&
               fixedSteps < MAX_FIXED_STEPS &&
               running)
        {
            Update(static_cast<float>(FIXED_TIMESTEP));
            accumulator -= FIXED_TIMESTEP;
            ++fixedSteps;
        }

        // Drop excessive backlog rather than entering the spiral of death.
        if (fixedSteps == MAX_FIXED_STEPS &&
            accumulator >= FIXED_TIMESTEP)
        {
            accumulator = 0.0;
        }

        // Render once per outer frame; simulation remains fixed at 60 Hz.
        Render();
    }
}

// -------------------------------------------------------
void Engine::Shutdown()
{
    WaitForGPU();
    ShowCursor(TRUE);
    ClipCursor(nullptr);
    physics.Shutdown();
    Logger::Info("[SoulSpiderCore] Clean shutdown");
    Logger::Shutdown();
}