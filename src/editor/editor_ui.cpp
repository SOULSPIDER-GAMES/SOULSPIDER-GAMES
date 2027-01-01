#include "editor_ui.h"
#include "../scene/scene.h"
#include <imgui.h>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace {
const ImGuiWindowFlags kPanelFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
const char *ObjectTypeName(SceneObjectType t) {
    switch (t) { case SceneObjectType::Mesh:return "Mesh"; case SceneObjectType::Camera:return "Camera";
    case SceneObjectType::DirectionalLight:return "Directional Light"; default:return "Empty"; }
}
void PanelHeader(const char *t,const char *s=nullptr) { ImGui::TextUnformatted(t); if(s){ImGui::SameLine();ImGui::TextDisabled("%s",s);} ImGui::Separator(); }
void DrawHierarchy(Scene &scene) {
    PanelHeader("HIERARCHY","Scene");
    if(ImGui::Button("+ Create",ImVec2(-1,27))) ImGui::OpenPopup("CreateObjectMenu");
    if(ImGui::BeginPopup("CreateObjectMenu")) {
        if(ImGui::MenuItem("Empty GameObject")) scene.CreateObject("GameObject");
        if(ImGui::MenuItem("Cube")) scene.CreateObject("Cube",SceneObjectType::Mesh);
        if(ImGui::MenuItem("Camera")) scene.CreateObject("Camera",SceneObjectType::Camera);
        if(ImGui::MenuItem("Directional Light")) scene.CreateObject("Directional Light",SceneObjectType::DirectionalLight);
        ImGui::EndPopup();
    }
    ImGui::Spacing(); ImGui::TextDisabled("SCENE OBJECTS  (%zu)",scene.GetObjectCount());
    ImGui::BeginChild("HierarchyObjects",ImVec2(0,-36),false);
    for(const GameObject &o:scene.GetObjects()) {
        bool selected=scene.GetSelectedObject()&&scene.GetSelectedObject()->id==o.id;
        const char *prefix=o.type==SceneObjectType::Mesh?"[M] ":o.type==SceneObjectType::Camera?"[C] ":o.type==SceneObjectType::DirectionalLight?"[L] ":"[ ] ";
        std::string label=std::string(prefix)+o.name+"##"+std::to_string(o.id);
        if(ImGui::Selectable(label.c_str(),selected)) scene.SelectObject(o.id);
    }
    ImGui::EndChild();
    if(ImGui::Button("Delete Selected",ImVec2(-1,28))) if(GameObject *o=scene.GetSelectedObject()) scene.DestroyObject(o->id);
}
void DrawInspector(Scene &scene) {
    PanelHeader("INSPECTOR"); GameObject *o=scene.GetSelectedObject();
    if(!o){ImGui::TextDisabled("Select an object to inspect.");return;}
    char name[128]={};o->name.copy(name,(std::min)(o->name.size(),sizeof(name)-1));
    if(ImGui::InputText("Name",name,sizeof(name)))o->name=name;
    ImGui::TextDisabled("%s | ID %llu",ObjectTypeName(o->type),static_cast<unsigned long long>(o->id));
    ImGui::Checkbox("Active",&o->active);
    if(ImGui::CollapsingHeader("Transform",ImGuiTreeNodeFlags_DefaultOpen)){
        ImGui::DragFloat3("Position",glm::value_ptr(o->transform.position),0.05f);
        ImGui::DragFloat3("Rotation",glm::value_ptr(o->transform.rotation),0.5f);
        ImGui::DragFloat3("Scale",glm::value_ptr(o->transform.scale),0.05f);
        if(ImGui::Button("Reset Transform",ImVec2(-1,25)))o->transform=Transform{};
    }
    if(ImGui::CollapsingHeader("Mesh Renderer"))ImGui::TextDisabled(o->type==SceneObjectType::Mesh?"Built-in cube mesh":"No mesh renderer.");
    if(ImGui::CollapsingHeader("Components"))ImGui::TextDisabled("Component system is a future milestone.");
}
void DrawProjectAndConsole() {
    if(!ImGui::BeginTabBar("BottomTabs"))return;
    if(ImGui::BeginTabItem("Project")) {
        ImGui::TextDisabled("ASSETS     This PC  >  SoulSpider  >  Assets");ImGui::Separator();
        ImGui::Text("[Folder] Scenes");ImGui::SameLine(130);ImGui::Text("[Folder] Materials");
        ImGui::SameLine(280);ImGui::Text("[Folder] Meshes");ImGui::SameLine(410);ImGui::Text("[Folder] Textures");
        ImGui::EndTabItem();
    }
    if(ImGui::BeginTabItem("Console")) {
        ImGui::TextDisabled("[Engine] DirectX 12 renderer initialized");
        ImGui::TextDisabled("[Editor] Hold right mouse and use WASD to navigate the Scene View");ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
}
void PickViewportObject(Scene &scene,const ImVec2 &mouse,float w,float h,const glm::vec3 &pos,const glm::vec3 &front,const glm::vec3 &up) {
    if(w<=0||h<=0)return;
    float nx=2.0f*mouse.x/w-1.0f,ny=1.0f-2.0f*mouse.y/h;
    glm::mat4 p=glm::perspective(glm::radians(60.0f),w/h,0.1f,2000.0f);
    glm::mat4 v=glm::lookAt(pos,pos+front,up),inv=glm::inverse(p*v);
    glm::vec4 a=inv*glm::vec4(nx,ny,-1,1),b=inv*glm::vec4(nx,ny,1,1);
    a/=a.w;b/=b.w;glm::vec3 origin(a),dir=glm::normalize(glm::vec3(b-a));
    float nearest=(std::numeric_limits<float>::max)();std::uint64_t id=0;
    for(const GameObject &o:scene.GetObjects()) {
        if(!o.active||o.type!=SceneObjectType::Mesh||o.name=="Ground")continue;
        float s=(std::max)(glm::abs(o.transform.scale.x),(std::max)(glm::abs(o.transform.scale.y),glm::abs(o.transform.scale.z)));
        float radius=(std::max)(0.25f,s*0.87f);glm::vec3 offset=origin-o.transform.position;
        float q=glm::dot(offset,dir),c=glm::dot(offset,offset)-radius*radius,d=q*q-c;
        if(d<0)continue;float t=-q-std::sqrt(d);if(t>=0&&t<nearest){nearest=t;id=o.id;}
    }
    if(id)scene.SelectObject(id);else scene.ClearSelection();
}
}

void DrawEditorUI(Scene &scene,bool &playing,float dpi,float w,float h,float &speed,
                  const glm::vec3 &cameraPos,const glm::vec3 &cameraFront,const glm::vec3 &cameraUp) {
    float left=(std::min)(238.0f*dpi,w*0.25f),right=(std::min)(286.0f*dpi,w*0.28f);
    float top=68.0f*dpi,bottom=142.0f*dpi,content=(std::max)(100.0f,h-top-bottom);
    float viewportW=(std::max)(100.0f,w-left-right);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(10,8));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,1);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(7,6));

    ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(w,top),ImGuiCond_Always);
    if(ImGui::Begin("##TopWorkspace",nullptr,kPanelFlags|ImGuiWindowFlags_MenuBar)) {
        if(ImGui::BeginMenuBar()) {
            if(ImGui::BeginMenu("File")) {
                ImGui::MenuItem("New Scene",nullptr,false,false);ImGui::MenuItem("Save Scene","Ctrl+S",false,false);
                ImGui::Separator();ImGui::MenuItem("Exit",nullptr,false,false);ImGui::EndMenu();
            }
            if(ImGui::BeginMenu("Actions")) {
                if(ImGui::MenuItem("Create Empty"))scene.CreateObject("GameObject");
                if(ImGui::MenuItem("Create Cube"))scene.CreateObject("Cube",SceneObjectType::Mesh);
                if(ImGui::MenuItem("Create Camera"))scene.CreateObject("Camera",SceneObjectType::Camera);
                ImGui::Separator();
                if(ImGui::MenuItem("Delete Selected"))if(GameObject *o=scene.GetSelectedObject())scene.DestroyObject(o->id);
                if(ImGui::MenuItem("Reset Selected Transform"))if(GameObject *o=scene.GetSelectedObject())o->transform=Transform{};
                ImGui::EndMenu();
            }
            if(ImGui::BeginMenu("Window")){ImGui::MenuItem("Hierarchy",nullptr,false,false);ImGui::MenuItem("Inspector",nullptr,false,false);ImGui::MenuItem("Project",nullptr,false,false);ImGui::EndMenu();}
            ImGui::EndMenuBar();
        }
        ImGui::SetCursorPosY(ImGui::GetCursorPosY()+1);ImGui::TextDisabled("SOULSPIDER");ImGui::SameLine();ImGui::TextUnformatted("Scene Editor");
        ImGui::SameLine(w*0.5f-88);
        if(playing){if(ImGui::Button("■  STOP",ImVec2(84,26)))playing=false;}
        else if(ImGui::Button("▶  PLAY",ImVec2(84,26)))playing=true;
        ImGui::SameLine();ImGui::TextDisabled(playing?"PLAY MODE":"EDIT MODE");
        ImGui::SameLine(w-130);ImGui::TextDisabled("DX12 | %.0f%%",dpi*100);
    }ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(0,top),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(left,content),ImGuiCond_Always);
    if(ImGui::Begin("##HierarchyPanel",nullptr,kPanelFlags))DrawHierarchy(scene);ImGui::End();
    ImGui::SetNextWindowPos(ImVec2(w-right,top),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(right,content),ImGuiCond_Always);
    if(ImGui::Begin("##InspectorPanel",nullptr,kPanelFlags))DrawInspector(scene);ImGui::End();
    ImGui::SetNextWindowPos(ImVec2(0,h-bottom),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(w,bottom),ImGuiCond_Always);
    if(ImGui::Begin("##ProjectPanel",nullptr,kPanelFlags))DrawProjectAndConsole();ImGui::End();

    ImGuiIO &io=ImGui::GetIO();ImVec2 mouse=io.MousePos;
    bool inViewport=mouse.x>=left&&mouse.x<w-right&&mouse.y>=top&&mouse.y<h-bottom;
    if(inViewport&&ImGui::IsMouseClicked(ImGuiMouseButton_Left)&&!io.WantCaptureMouse)
        PickViewportObject(scene,mouse,w,h,cameraPos,cameraFront,cameraUp);
    if(inViewport&&io.KeyCtrl&&io.MouseWheel!=0.0f)
        speed=glm::clamp(speed*std::pow(1.15f,io.MouseWheel),0.1f,2.0f);

    ImGui::SetNextWindowPos(ImVec2(left,top),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(viewportW,content),ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0);
    if(ImGui::Begin("##SceneViewportOverlay",nullptr,kPanelFlags|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoInputs)) {
        ImGui::TextDisabled("SCENE VIEW");ImGui::SameLine();ImGui::TextDisabled("| Right Mouse: look | WASD: move | Shift: boost");
        ImGui::SetCursorPosY(content-28);ImGui::TextDisabled("Speed %.1fx | Ctrl + Wheel (0.1x - 2.0x)",speed);
    }ImGui::End();
    ImGui::PopStyleVar(4);
}
