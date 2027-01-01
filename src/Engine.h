#pragma once
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "Physics.h"

static const int WIDTH = 1280;
static const int HEIGHT = 720;
static const int FRAME_COUNT = 2;

// Fixed-step simulation settings
static constexpr double FIXED_TIMESTEP = 1.0 / 60.0;
static constexpr double MAX_FRAME_DELTA = 0.25;
static constexpr int MAX_FIXED_STEPS = 8;

struct SceneConstants
{
    float mvp[16];       // model view projection
    float model[16];     // model matrix for lighting
    float lightDir[4];   // light direction
    float lightColor[4]; // light color
    float ambient[4];    // ambient color
    int isSkybox;        // 1 if drawing skybox
    float pad[3];
};

class Engine
{
public:
    HWND hwnd = nullptr;
    HINSTANCE hInstance = nullptr;
    bool running = true;

    // DX12 core
    ID3D12Device *device = nullptr;
    IDXGISwapChain3 *swapChain = nullptr;
    ID3D12CommandQueue *commandQueue = nullptr;
    ID3D12DescriptorHeap *rtvHeap = nullptr;
    ID3D12DescriptorHeap *dsvHeap = nullptr; // depth
    ID3D12Resource *renderTargets[FRAME_COUNT] = {};
    ID3D12Resource *depthBuffer = nullptr; // depth
    ID3D12CommandAllocator *commandAllocator = nullptr;
    ID3D12GraphicsCommandList *commandList = nullptr;
    ID3D12Fence *fence = nullptr;
    ID3D12RootSignature *rootSignature = nullptr;
    ID3D12PipelineState *pipelineState = nullptr; // scene
    ID3D12PipelineState *skyboxPSO = nullptr;     // skybox
    ID3D12Resource *constantBuffer = nullptr;
    UINT8 *cbData = nullptr;
    UINT rtvDescSize = 0;
    UINT frameIndex = 0;
    HANDLE fenceEvent = nullptr;
    UINT64 fenceValue = 0;

    // Geometry
    ID3D12Resource *cubeVB = nullptr;
    ID3D12Resource *cubeIB = nullptr;
    D3D12_VERTEX_BUFFER_VIEW cubeVBView = {};
    D3D12_INDEX_BUFFER_VIEW cubeIBView = {};

    ID3D12Resource *skyVB = nullptr;
    ID3D12Resource *skyIB = nullptr;
    D3D12_VERTEX_BUFFER_VIEW skyVBView = {};
    D3D12_INDEX_BUFFER_VIEW skyIBView = {};

    // Camera
    glm::vec3 cameraPos = glm::vec3(0.0f, 3.0f, -10.0f);
    glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, 1.0f);
    glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
    float yaw = 90.0f;
    float pitch = 0.0f;
    float lastMouseX = WIDTH / 2.0f;
    float lastMouseY = HEIGHT / 2.0f;
    bool firstMouse = true;

    // Physics
    Physics physics;

    void Init();
    void Run();
    void Shutdown();

private:
    void InitWindow();
    void InitDX12();
    void InitDepthBuffer();
    void InitShaders();
    void InitCubeGeometry();
    void InitSkyboxGeometry();
    void InitConstantBuffer();
    void WaitForGPU();
    void HandleInput(float deltaTime);
    void Update(float deltaTime);
    void Render();
    bool UploadBuffer(const void *data, UINT size,
                      ID3D12Resource **buffer);

    LARGE_INTEGER freq = {};
    LARGE_INTEGER lastTime = {};
    LARGE_INTEGER currTime = {};
};