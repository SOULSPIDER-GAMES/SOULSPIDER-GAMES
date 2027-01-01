#pragma once

// Private Win32 + DirectX 12 implementation.
// Do not include this header from public, scene, or editor headers.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../../Physics.h"
#include "../../core/engine_config.h"
#include "../../core/time_step.h"
#include "../../scene/scene.h"

struct SceneConstants
{
    float mvp[16];
    float model[16];
    float lightDir[4];
    float lightColor[4];
    float ambient[4];
    int isSkybox;
    float pad[3];
};

struct EngineImpl
{
    HWND hwnd = nullptr;
    HINSTANCE hInstance = nullptr;
    bool running = true;
    bool cursorCaptured = false;
    float dpiScale = 1.0f;
    UINT clientWidth = WIDTH;
    UINT clientHeight = HEIGHT;
    bool resizePending = false;
    float movementSpeed = 1.0f;
    RECT sceneViewport = {238, 68, WIDTH - 286, HEIGHT - 142};

    ID3D12Device *device = nullptr;
    IDXGISwapChain3 *swapChain = nullptr;
    ID3D12CommandQueue *commandQueue = nullptr;
    ID3D12DescriptorHeap *rtvHeap = nullptr;
    ID3D12DescriptorHeap *dsvHeap = nullptr;
    ID3D12DescriptorHeap *imguiSrvHeap = nullptr;
    ID3D12Resource *renderTargets[FRAME_COUNT] = {};
    ID3D12Resource *depthBuffer = nullptr;
    ID3D12CommandAllocator *commandAllocator = nullptr;
    ID3D12GraphicsCommandList *commandList = nullptr;
    ID3D12Fence *fence = nullptr;
    ID3D12RootSignature *rootSignature = nullptr;
    ID3D12PipelineState *pipelineState = nullptr;
    ID3D12PipelineState *skyboxPSO = nullptr;
    ID3D12Resource *constantBuffer = nullptr;
    UINT8 *cbData = nullptr;
    UINT rtvDescSize = 0;
    UINT frameIndex = 0;
    HANDLE fenceEvent = nullptr;
    UINT64 fenceValue = 0;

    ID3D12Resource *cubeVB = nullptr;
    ID3D12Resource *cubeIB = nullptr;
    D3D12_VERTEX_BUFFER_VIEW cubeVBView = {};
    D3D12_INDEX_BUFFER_VIEW cubeIBView = {};
    ID3D12Resource *skyVB = nullptr;
    ID3D12Resource *skyIB = nullptr;
    D3D12_VERTEX_BUFFER_VIEW skyVBView = {};
    D3D12_INDEX_BUFFER_VIEW skyIBView = {};

    glm::vec3 cameraPos = glm::vec3(0.0f, 3.0f, -10.0f);
    glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, 1.0f);
    glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
    float yaw = 90.0f;
    float pitch = 0.0f;
    float lastMouseX = WIDTH / 2.0f;
    float lastMouseY = HEIGHT / 2.0f;
    bool firstMouse = true;
    float mouseSensitivity = 0.08f;

    Scene scene;
    bool editorPlaying = false;

    Physics physics;
    TimeStep timeStep;

    void Init();
    void Run();
    void Shutdown();
    void SetCursorCaptured(bool capture);
    void InitWindow();
    void InitDX12();
    void InitImGui();
    void ShutdownImGui();
    void InitDepthBuffer();
    void ResizeSwapChain();
    void InitShaders();
    void InitCubeGeometry();
    void InitSkyboxGeometry();
    void InitConstantBuffer();
    void WaitForGPU();
    void HandleInput(float deltaTime);
    void Update(float deltaTime);
    void StepPhysics(float deltaTime);
    void Render();
    bool UploadBuffer(const void *data, UINT size, ID3D12Resource **buffer);
};
