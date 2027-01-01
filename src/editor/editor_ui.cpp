#include "editor_ui.h"

#include "../scene/scene.h"

#include <imgui.h>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>

namespace
{
const char *ObjectTypeName(SceneObjectType type)
{
    switch (type)
    {
    case SceneObjectType::Mesh: return "Mesh";
    case SceneObjectType::Camera: return "Camera";
    case SceneObjectType::DirectionalLight: return "Directional Light";
    case SceneObjectType::Empty:
    default: return "Empty";
    }
}

void CreateObjectButton(const char *label, const char *name,
                        SceneObjectType type, Scene &scene)
{
    if (ImGui::Button(label))
        scene.CreateObject(name, type);
}
}

void DrawEditorUI(Scene &scene, bool &isPlaying, float dpiScale,
                  float framebufferWidth, float framebufferHeight)
{
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(250.0f, 500.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Hierarchy"))
    {
        ImGui::TextDisabled("%zu scene objects", scene.GetObjectCount());
        ImGui::Separator();

        CreateObjectButton("+ Empty", "GameObject", SceneObjectType::Empty, scene);
        ImGui::SameLine();
        CreateObjectButton("+ Mesh", "Cube", SceneObjectType::Mesh, scene);

        if (ImGui::Button("+ Camera"))
            scene.CreateObject("Camera", SceneObjectType::Camera);
        ImGui::SameLine();
        if (ImGui::Button("+ Light"))
            scene.CreateObject("Directional Light", SceneObjectType::DirectionalLight);

        ImGui::Separator();
        for (const GameObject &object : scene.GetObjects())
        {
            const bool selected = scene.GetSelectedObject() &&
                                  scene.GetSelectedObject()->id == object.id;
            const std::string label = object.name + "##" + std::to_string(object.id);
            if (ImGui::Selectable(label.c_str(), selected))
                scene.SelectObject(object.id);
        }

        if (ImGui::Button("Delete Selected"))
        {
            if (GameObject *selected = scene.GetSelectedObject())
                scene.DestroyObject(selected->id);
        }
    }
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(980.0f, 0.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 500.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Inspector"))
    {
        GameObject *object = scene.GetSelectedObject();
        if (!object)
        {
            ImGui::TextDisabled("Select an object in the Hierarchy.");
        }
        else
        {
            char nameBuffer[128] = {};
            const std::size_t copyLength =
                object->name.size() < sizeof(nameBuffer) - 1
                    ? object->name.size() : sizeof(nameBuffer) - 1;
            object->name.copy(nameBuffer, copyLength);
            if (ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer)))
                object->name = nameBuffer;

            ImGui::TextDisabled("%s  |  ID %llu",
                ObjectTypeName(object->type),
                static_cast<unsigned long long>(object->id));
            ImGui::Separator();
            ImGui::Checkbox("Active", &object->active);
            ImGui::Spacing();
            ImGui::TextUnformatted("Transform");
            ImGui::DragFloat3("Position",
                glm::value_ptr(object->transform.position), 0.1f);
            ImGui::DragFloat3("Rotation",
                glm::value_ptr(object->transform.rotation), 0.5f);
            ImGui::DragFloat3("Scale",
                glm::value_ptr(object->transform.scale), 0.1f);
            if (ImGui::Button("Reset Transform"))
                object->transform = Transform{};
        }
    }
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(250.0f, 0.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(500.0f, 48.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Scene Toolbar", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar))
    {
        ImGui::TextUnformatted("SOULSPIDER EDITOR");
        ImGui::SameLine(230.0f);
        if (isPlaying)
        {
            if (ImGui::Button("Stop"))
                isPlaying = false;
        }
        else if (ImGui::Button("Play"))
        {
            isPlaying = true;
        }
        ImGui::SameLine();
        ImGui::TextDisabled(isPlaying ? "PLAYING" : "EDIT MODE");
    }
    ImGui::End();

    // ImGui mouse coordinates are relative to the client area. Convert them
    // to framebuffer pixels so the readout remains correct under DPI scaling.
    const ImGuiIO &io = ImGui::GetIO();
    const bool mouseValid = std::isfinite(io.MousePos.x) &&
                            std::isfinite(io.MousePos.y) &&
                            io.MousePos.x >= 0.0f && io.MousePos.y >= 0.0f;
    const float scaleX = io.DisplaySize.x > 0.0f
        ? framebufferWidth / io.DisplaySize.x : 1.0f;
    const float scaleY = io.DisplaySize.y > 0.0f
        ? framebufferHeight / io.DisplaySize.y : 1.0f;

    ImGui::SetNextWindowPos(ImVec2(0.0f, io.DisplaySize.y - 28.0f),
                            ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, 28.0f),
                             ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(10.0f * dpiScale, 3.0f * dpiScale));
    if (ImGui::Begin("##EditorStatusBar", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (mouseValid)
            ImGui::Text("Mouse: %.0f, %.0f px",
                io.MousePos.x * scaleX, io.MousePos.y * scaleY);
        else
            ImGui::TextDisabled("Mouse: outside window");

        ImGui::SameLine();
        ImGui::TextDisabled("| UI scale: %.0f%%", dpiScale * 100.0f);
        ImGui::SameLine();
        ImGui::TextDisabled("| Client / framebuffer coordinates");
    }
    ImGui::End();
    ImGui::PopStyleVar();
}
