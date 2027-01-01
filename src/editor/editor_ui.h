#pragma once
#include <glm/glm.hpp>
class Scene;
void DrawEditorUI(Scene &scene,bool &isPlaying,float dpiScale,float framebufferWidth,float framebufferHeight,
                  float &movementSpeed,const glm::vec3 &cameraPos,const glm::vec3 &cameraFront,const glm::vec3 &cameraUp);
