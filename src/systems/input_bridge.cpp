#include "../render/dx12/dx12_backend.h"
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
void EngineImpl::HandleInput(float dt)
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
