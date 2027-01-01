#include "engine.h"

#include <memory>
#include <utility>

#include "../render/dx12/dx12_backend.h"
#include "log.h"

Engine::Engine()
    : impl_(std::make_unique<EngineImpl>())
{
}

Engine::~Engine() = default;
Engine::Engine(Engine &&) noexcept = default;
Engine &Engine::operator=(Engine &&) noexcept = default;

void Engine::Init()
{
    impl_->Init();
}

void Engine::Run()
{
    impl_->Run();
}

void Engine::Shutdown()
{
    if (impl_)
        impl_->Shutdown();
}

void EngineImpl::Init()
{
    Logger::Initialize("logs/SoulSpiderCore.log");
    InitWindow();
    InitDX12();
    InitImGui();
    InitDepthBuffer();
    InitShaders();
    InitCubeGeometry();
    InitSkyboxGeometry();
    InitConstantBuffer();
    physics.Init();
    timeStep.Initialize();

    Logger::Info("[SoulSpiderCore] Ready!");
    Logger::Info("[Controls] WASD=move  QE=up/down  Mouse=look  ESC=pause menu");
}

void EngineImpl::Run()
{
    MSG msg = {};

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

        if (paused)
        {
            Render();
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 16, QS_ALLINPUT);
            continue;
        }

        timeStep.AdvanceFrame();

        int fixedSteps = 0;
        while (timeStep.HasFixedStep() &&
               fixedSteps < MAX_FIXED_STEPS &&
               running)
        {
            Update(static_cast<float>(FIXED_TIMESTEP));
            timeStep.ConsumeFixedStep();
            ++fixedSteps;
        }

        // Drop excessive backlog rather than entering the spiral of death.
        timeStep.DropExcessBacklog(fixedSteps);

        // Render once per outer frame; simulation remains fixed at 60 Hz.
        Render();
    }
}

void EngineImpl::Shutdown()
{
    WaitForGPU();
    ShutdownImGui();
    ShowCursor(TRUE);
    ClipCursor(nullptr);
    physics.Shutdown();
    Logger::Info("[SoulSpiderCore] Clean shutdown");
    Logger::Shutdown();
}

void EngineImpl::Update(float deltaTime)
{
    HandleInput(deltaTime);
    StepPhysics(deltaTime);
}
