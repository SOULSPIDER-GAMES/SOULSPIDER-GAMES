#include "../render/dx12/dx12_backend.h"
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

void EngineImpl::HandleInput(float dt)
{
    // The editor owns the pointer in Edit mode. Camera input is only active
    // after Play captures the mouse.
    if (!editorPlaying || paused)
        return;

    const float speed = 15.0f * dt;
    const glm::vec3 right = glm::normalize(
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

    // GetCursorPos returns desktop coordinates. Convert to client coordinates
    // before calculating deltas; otherwise window position and DPI skew input.
    POINT mousePosition = {};
    if (!GetCursorPos(&mousePosition) ||
        !ScreenToClient(hwnd, &mousePosition))
        return;

    if (firstMouse)
    {
        lastMouseX = static_cast<float>(mousePosition.x);
        lastMouseY = static_cast<float>(mousePosition.y);
        firstMouse = false;
    }

    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const float dx = (static_cast<float>(mousePosition.x) - lastMouseX) *
                     mouseSensitivity / scale;
    const float dy = (lastMouseY - static_cast<float>(mousePosition.y)) *
                     mouseSensitivity / scale;
    yaw += dx;
    pitch = glm::clamp(pitch + dy, -89.0f, 89.0f);

    cameraFront = glm::normalize(glm::vec3(
        cos(glm::radians(yaw)) * cos(glm::radians(pitch)),
        sin(glm::radians(pitch)),
        sin(glm::radians(yaw)) * cos(glm::radians(pitch))));

    // Recenter in client coordinates, then convert to desktop coordinates.
    RECT clientRect = {};
    if (!GetClientRect(hwnd, &clientRect))
        return;

    POINT center = {
        (clientRect.right - clientRect.left) / 2,
        (clientRect.bottom - clientRect.top) / 2
    };
    lastMouseX = static_cast<float>(center.x);
    lastMouseY = static_cast<float>(center.y);

    if (ClientToScreen(hwnd, &center))
        SetCursorPos(center.x, center.y);
}
