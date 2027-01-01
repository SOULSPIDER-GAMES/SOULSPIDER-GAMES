#include "../render/dx12/dx12_backend.h"

void EngineImpl::StepPhysics(float deltaTime)
{
    physics.Step(deltaTime);
}
