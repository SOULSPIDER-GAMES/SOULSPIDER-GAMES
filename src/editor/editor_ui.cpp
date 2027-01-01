#include "editor_ui.h"

#include "../scene/scene.h"

#include <imgui.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <string>

namespace
{
const ImGuiWindowFlags kPanelFlags =
    ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
    ImGuiWindowFlags_NoSavedSettings;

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

void PanelHeader(const char *title, const char *subtitle = nullptr)
{
    ImGui::TextUnformatted(title);
    if (subtitle)
    {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", subtitle);
    }
    ImGui::Separator();
}

void DrawHierarchy(Scene &scene)
{
    PanelHeader("HIERARCHY", "Scene");
    if (ImGui::Button("+ Create", ImVec2(-1.0f, 27.0f)))
        ImGui::OpenPopup("CreateObjectMenu");

    if (ImGui::BeginPopup("CreateObjectMenu"))
    {
        if (ImGui::MenuItem("Empty GameObject"))
            scene.CreateObject("GameObject", SceneObjectType::Empty);
        if (ImGui::MenuItem("Cube"))
            scene.CreateObject("Cube", SceneObjectType::Mesh);
        if (ImGui::MenuItem("Camera"))
            scene.CreateObject("Camera", SceneObjectType::Camera);
        if (ImGui::MenuItem("Directional Light"))
            scene.CreateObject("Directional Light", SceneObjectType::DirectionalLight);
        ImGui::EndPopup();
    }

    ImGui::Spacing();
    ImGui::TextDisabled("SCENE OBJECTS  (%zu)", scene.GetObjectCount());
    ImGui::BeginChild("HierarchyObjects", ImVec2(0.0f, -36.0f), false);
    for (const GameObject &object : scene.GetObjects())
    {
        const bool selected = scene.GetSelectedObject() &&
                              scene.GetSelectedObject()->id == object.id;
        const char *prefix = object.type == SceneObjectType::Mesh ? "[M] " :
            object.type == SceneObjectType::Camera ? "[C] " :
            object.type == SceneObjectType::DirectionalLight ? "[L] " : "[ ] ";
        const std::string label = std::string(prefix) + object.name +
                                  "##" + std::to_string(object.id);
        if (ImGui::Selectable(label.c_str(), selected))
            scene.SelectObject(object.id);
    }
    ImGui::EndChild();

    if (ImGui::Button("Delete Selected", ImVec2(-1.0f, 28.0f)))
    {
        if (GameObject *selected = scene.GetSelectedObject())
            scene.DestroyObject(selected->id);
    }
}

void DrawInspector(Scene &scene)
{
    PanelHeader("INSPECTOR");
    GameObject *object = scene.GetSelectedObject();
    if (!object)
    {
        ImGui::TextDisabled("Select a GameObject to inspect its components.");
        return;
    }

    char nameBuffer[128] = {};
    const std::size_t length = (std::min)(object->name.size(), sizeof(nameBuffer) - 1);
    object->name.copy(nameBuffer, length);
    if (ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer)))
        object->name = nameBuffer;

    ImGui::TextDisabled("%s  |  ID %llu",
        ObjectTypeName(object->type),
        static_cast<unsigned long long>(object->id));
    ImGui::Checkbox("Active", &object->active);
    ImGui::Spacing();
    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::DragFloat3("Position", glm::value_ptr(object->transform.position), 0.05f);
        ImGui::DragFloat3("Rotation", glm::value_ptr(object->transform.rotation), 0.5f);
        ImGui::DragFloat3("Scale", glm::value_ptr(object->transform.scale), 0.05f);
        if (ImGui::Button("Reset Transform", ImVec2(-1.0f, 25.0f)))
            object->transform = Transform{};
    }

    if (ImGui::CollapsingHeader("Mesh Renderer"))
    {
        if (object->type == SceneObjectType::Mesh)
            ImGui::TextDisabled("Built-in cube mesh");
        else
            ImGui::TextDisabled("No mesh renderer on this object.");
    }
    if (ImGui::CollapsingHeader("Components"))
        ImGui::TextDisabled("Component system is the next engine milestone.");
}

void DrawProjectAndConsole()
{
    if (ImGui::BeginTabBar("BottomTabs"))
    {
        if (ImGui::BeginTabItem("Project"))
        {
            ImGui::TextDisabled("ASSETS");
            ImGui::SameLine(110.0f);
            ImGui::TextDisabled("This PC  >  SoulSpider  >  Assets");
            ImGui::Separator();
            ImGui::Text("[Folder] Scenes");
            ImGui::SameLine(130.0f);
            ImGui::Text("[Folder] Materials");
            ImGui::SameLine(280.0f);
            ImGui::Text("[Folder] Meshes");
            ImGui::SameLine(410.0f);
            ImGui::Text("[Folder] Textures");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Console"))
        {
            ImGui::TextDisabled("[Engine] DirectX 12 renderer initialized");
            ImGui::TextDisabled("[Scene] %s objects loaded", "Scene");
            ImGui::TextDisabled("[Editor] Scene workspace ready");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}
}

void DrawEditorUI(Scene &scene, bool &isPlaying, float dpiScale,
                  float framebufferWidth, float framebufferHeight)
{
    const float width = framebufferWidth;
    const float height = framebufferHeight;
    const float leftWidth = 238.0f * dpiScale;
    const float rightWidth = 286.0f * dpiScale;
    const float topHeight = 76.0f * dpiScale;
    const float bottomHeight = 154.0f * dpiScale;
    const float contentHeight = (std::max)(180.0f, height - topHeight - bottomHeight);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(7.0f, 6.0f));

    // Main menu and editor toolbar.
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, topHeight), ImGuiCond_Always);
    if (ImGui::Begin("##TopWorkspace", nullptr,
        kPanelFlags | ImGuiWindowFlags_MenuBar))
    {
        if (ImGui::BeginMenuBar())
        {
            if (ImGui::BeginMenu("File"))
            {
                ImGui::MenuItem("New Scene", "Ctrl+N", false, false);
                ImGui::MenuItem("Save Scene", "Ctrl+S", false, false);
                ImGui::Separator();
                ImGui::MenuItem("Exit", nullptr, false, false);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit"))
            {
                ImGui::MenuItem("Undo", "Ctrl+Z", false, false);
                ImGui::MenuItem("Redo", "Ctrl+Y", false, false);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("GameObject"))
            {
                if (ImGui::MenuItem("Create Empty")) scene.CreateObject("GameObject");
                if (ImGui::MenuItem("Create Cube")) scene.CreateObject("Cube", SceneObjectType::Mesh);
                if (ImGui::MenuItem("Create Camera")) scene.CreateObject("Camera", SceneObjectType::Camera);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Window"))
            {
                ImGui::MenuItem("Hierarchy");
                ImGui::MenuItem("Inspector");
                ImGui::MenuItem("Project");
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }

        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f);
        ImGui::TextDisabled("SOULSPIDER");
        ImGui::SameLine();
        ImGui::TextUnformatted("Scene Editor");
        ImGui::SameLine(width * 0.5f - 112.0f);
        if (isPlaying)
        {
            if (ImGui::Button("■  STOP", ImVec2(76.0f, 27.0f)))
                isPlaying = false;
        }
        else
        {
            if (ImGui::Button("▶  PLAY", ImVec2(76.0f, 27.0f)))
                isPlaying = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled();
        ImGui::Button("Ⅱ  PAUSE", ImVec2(76.0f, 27.0f));
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextDisabled(isPlaying ? "PLAY MODE" : "EDIT MODE");
        ImGui::SameLine(width - 128.0f);
        ImGui::TextDisabled("DX12  |  %.0f%%", dpiScale * 100.0f);
    }
    ImGui::End();

    // Left hierarchy.
    ImGui::SetNextWindowPos(ImVec2(0, topHeight), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(leftWidth, contentHeight), ImGuiCond_Always);
    if (ImGui::Begin("##HierarchyPanel", nullptr, kPanelFlags))
        DrawHierarchy(scene);
    ImGui::End();

    // Right inspector.
    ImGui::SetNextWindowPos(ImVec2(width - rightWidth, topHeight), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(rightWidth, contentHeight), ImGuiCond_Always);
    if (ImGui::Begin("##InspectorPanel", nullptr, kPanelFlags))
        DrawInspector(scene);
    ImGui::End();

    // Bottom project / console dock.
    ImGui::SetNextWindowPos(ImVec2(0, height - bottomHeight), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, bottomHeight), ImGuiCond_Always);
    if (ImGui::Begin("##ProjectPanel", nullptr, kPanelFlags))
        DrawProjectAndConsole();
    ImGui::End();

    // Viewport overlay occupies the space between the editor panels.
    const float viewportWidth = (std::max)(100.0f, width - leftWidth - rightWidth);
    ImGui::SetNextWindowPos(ImVec2(leftWidth, topHeight), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(viewportWidth, contentHeight), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.0f);
    if (ImGui::Begin("##SceneViewportOverlay", nullptr,
        kPanelFlags | ImGuiWindowFlags_NoBackground))
    {
        ImGui::TextDisabled("SCENE VIEW");
        ImGui::SameLine();
        ImGui::TextDisabled("| 3D Workspace");
        ImGui::SameLine();
        ImGui::SetCursorPosX(viewportWidth - 186.0f);
        ImGui::BeginDisabled();
        ImGui::Button("Move");
        ImGui::SameLine();
        ImGui::Button("Rotate");
        ImGui::SameLine();
        ImGui::Button("Scale");
        ImGui::EndDisabled();
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        ImGui::SetCursorPosY(contentHeight - 28.0f);
        ImGui::TextDisabled("Perspective   |   Mouse %.0f, %.0f",
                            mouse.x, mouse.y);
    }
    ImGui::End();

    ImGui::PopStyleVar(4);
}
