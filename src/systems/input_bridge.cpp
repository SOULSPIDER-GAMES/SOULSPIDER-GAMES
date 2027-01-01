#include "../render/dx12/dx12_backend.h"
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
void EngineImpl::HandleInput(float dt)
{
    if(editorPlaying)return;
    POINT p={};
    if(!GetCursorPos(&p)||!ScreenToClient(hwnd,&p))return;
    const bool inViewport=p.x>=sceneViewport.left&&p.x<sceneViewport.right&&p.y>=sceneViewport.top&&p.y<sceneViewport.bottom;
    const bool looking=inViewport&&(GetAsyncKeyState(VK_RBUTTON)&0x8000);
    if(!looking){firstMouse=true;return;}
    if(firstMouse){lastMouseX=static_cast<float>(p.x);lastMouseY=static_cast<float>(p.y);firstMouse=false;}
    else{
        const float dpi = dpiScale > 0.0f ? dpiScale : 1.0f;
        yaw+=(static_cast<float>(p.x)-lastMouseX)*mouseSensitivity/dpi;
        pitch=glm::clamp(pitch+(lastMouseY-static_cast<float>(p.y))*mouseSensitivity/dpi,-89.0f,89.0f);
        cameraFront=glm::normalize(glm::vec3(std::cos(glm::radians(yaw))*std::cos(glm::radians(pitch)),
            std::sin(glm::radians(pitch)),std::sin(glm::radians(yaw))*std::cos(glm::radians(pitch))));
    }
    lastMouseX=static_cast<float>(p.x);lastMouseY=static_cast<float>(p.y);
    glm::vec3 right=glm::normalize(glm::cross(cameraFront,cameraUp));
    float boost=(GetAsyncKeyState(VK_SHIFT)&0x8000)?3.0f:1.0f;
    float speed=8.0f*movementSpeed*boost*dt;
    if(GetAsyncKeyState('W')&0x8000)cameraPos+=speed*cameraFront;
    if(GetAsyncKeyState('S')&0x8000)cameraPos-=speed*cameraFront;
    if(GetAsyncKeyState('A')&0x8000)cameraPos-=speed*right;
    if(GetAsyncKeyState('D')&0x8000)cameraPos+=speed*right;
    if(GetAsyncKeyState('Q')&0x8000)cameraPos.y-=speed;
    if(GetAsyncKeyState('E')&0x8000)cameraPos.y+=speed;
}
