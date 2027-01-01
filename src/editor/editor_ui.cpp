#include "editor_ui.h"
#include "../scene/scene.h"
#include "../core/log.h"
#include <imgui.h>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#define NOMINMAX
#include <windows.h>

namespace fs = std::filesystem;
namespace {
const ImGuiWindowFlags kPanelFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
std::vector<GameObject> g_clipboard;
std::size_t g_clipboardBytes = 0;
fs::path g_projectPath;
fs::path g_assetPath;
std::string g_projectMessage = "Assets directory";
char g_consoleFilter[128] = {};
bool g_consoleAutoScroll = true;
bool g_showInfo = true, g_showWarnings = true, g_showErrors = true;

const char *ObjectTypeName(SceneObjectType t) {
    switch (t) { case SceneObjectType::Mesh:return "Mesh"; case SceneObjectType::Camera:return "Camera";
    case SceneObjectType::DirectionalLight:return "Directional Light"; default:return "Empty"; }
}
void PanelHeader(const char *t,const char *s=nullptr) {
    ImGui::TextUnformatted(t); if(s){ImGui::SameLine();ImGui::TextDisabled("%s",s);} ImGui::Separator();
}
void EnsureProjectPaths() {
    if(g_projectPath.empty()) {
        std::error_code ec;
        g_projectPath=fs::current_path(ec);
        if(ec) g_projectPath=".";
        g_assetPath=g_projectPath/"Assets";
        fs::create_directories(g_assetPath,ec);
        if(ec) Logger::Warning("Could not create Assets directory: "+ec.message());
        else Logger::Info("Project assets directory: "+g_assetPath.string());
    }
}
std::string UniqueCopyName(const Scene &scene,const std::string &base) {
    for(unsigned n=1;n<10000;++n) {
        std::string candidate=base+" (Copy "+std::to_string(n)+")";
        bool used=false;
        for(const auto &o:scene.GetObjects()) if(o.name==candidate){used=true;break;}
        if(!used)return candidate;
    }
    return base+" Copy";
}
std::size_t ClipboardMemoryLimitBytes() {
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status)) return 64ull * 1024ull * 1024ull;
    // Reserve nearly all available RAM for the engine, renderer, OS and other applications.
    // The editor clipboard may use at most 1/16 of currently available physical memory,
    // with an absolute ceiling to prevent unexpectedly large allocations.
    const std::size_t hardLimit = 256u * 1024u * 1024u;
    const std::size_t availableBudget = static_cast<std::size_t>(status.ullAvailPhys / 16ull);
    return (std::min)(hardLimit, availableBudget);
}
std::size_t EstimatedObjectBytes(const GameObject &object) {
    return sizeof(GameObject) + object.name.capacity() + 1;
}
void ClearClipboard() {
    g_clipboard.clear();
    g_clipboard.shrink_to_fit();
    g_clipboardBytes = 0;
    Logger::Info("Editor clipboard cleared");
}
void CopySelected(Scene &scene) {
    GameObject *o=scene.GetSelectedObject();
    if(!o){Logger::Warning("Copy ignored: no selected object");return;}
    const std::size_t objectBytes = EstimatedObjectBytes(*o);
    const std::size_t memoryLimit = ClipboardMemoryLimitBytes();
    if (objectBytes > memoryLimit || g_clipboardBytes > memoryLimit - objectBytes) {
        const double usedMB = static_cast<double>(g_clipboardBytes) / (1024.0 * 1024.0);
        const double limitMB = static_cast<double>(memoryLimit) / (1024.0 * 1024.0);
        Logger::Warning("Copy rejected: editor clipboard memory limit reached (" +
                        std::to_string(usedMB) + " MB used / " +
                        std::to_string(limitMB) + " MB available). Clear clipboard or free system memory.");
        return;
    }
    g_clipboard.push_back(*o);
    g_clipboardBytes += objectBytes;
    Logger::Info("Copied '" + o->name + "' to editor clipboard (" +
                 std::to_string(g_clipboard.size()) + " objects, " +
                 std::to_string(static_cast<double>(g_clipboardBytes) / (1024.0 * 1024.0)) +
                 " MB estimated)");
}
void PasteClipboard(Scene &scene) {
    if(g_clipboard.empty()){Logger::Warning("Paste ignored: editor clipboard is empty");return;}
    std::size_t count=0;
    for(const GameObject &source:g_clipboard) {
        GameObject &dst=scene.CreateObject(UniqueCopyName(scene,source.name),source.type);
        dst.transform=source.transform; dst.transform.position.x+=1.0f+static_cast<float>(count)*0.25f;
        dst.active=source.active; ++count;
    }
    Logger::Info("Pasted "+std::to_string(count)+" object(s) from editor clipboard");
}
bool SaveSceneFile(const Scene &scene,const fs::path &path) {
    std::error_code ec; if(path.has_parent_path())fs::create_directories(path.parent_path(),ec);
    std::ofstream out(path,std::ios::trunc);
    if(!out)return false;
    out<<"SOULSPIDER_SCENE 1\n";
    for(const GameObject &o:scene.GetObjects()) {
        out<<o.id<<' '<<static_cast<int>(o.type)<<' '<<o.active<<' '<<std::quoted(o.name)<<' '
           <<o.transform.position.x<<' '<<o.transform.position.y<<' '<<o.transform.position.z<<' '
           <<o.transform.rotation.x<<' '<<o.transform.rotation.y<<' '<<o.transform.rotation.z<<' '
           <<o.transform.scale.x<<' '<<o.transform.scale.y<<' '<<o.transform.scale.z<<'\n';
    }
    return static_cast<bool>(out);
}
bool LoadSceneFile(Scene &scene,const fs::path &path) {
    std::ifstream in(path); std::string magic; int version=0;
    if(!(in>>magic>>version)||magic!="SOULSPIDER_SCENE"||version!=1)return false;
    Scene loaded;
    // Remove constructor defaults; only records in the file become part of the loaded scene.
    std::vector<std::uint64_t> defaults;
    for(const auto &o:loaded.GetObjects())defaults.push_back(o.id);
    for(auto id:defaults)loaded.DestroyObject(id);
    std::uint64_t oldId; int type; bool active; std::string name;
    Transform transform;
    while(in>>oldId>>type>>active>>std::quoted(name)
        >>transform.position.x>>transform.position.y>>transform.position.z
        >>transform.rotation.x>>transform.rotation.y>>transform.rotation.z
        >>transform.scale.x>>transform.scale.y>>transform.scale.z) {
        if(type<0||type>3)return false;
        GameObject &o=loaded.CreateObject(name,static_cast<SceneObjectType>(type));
        o.active=active;o.transform=transform;
    }
    if(!in.eof())return false;
    scene=std::move(loaded);
    Logger::Info("Loaded scene: "+path.string());
    return true;
}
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
    if(ImGui::Button("Delete Selected",ImVec2(-1,28))) if(GameObject *o=scene.GetSelectedObject()) {
        Logger::Info("Deleted object: "+o->name); scene.DestroyObject(o->id);
    }
}
void DrawInspector(Scene &scene) {
    PanelHeader("INSPECTOR"); GameObject *o=scene.GetSelectedObject();
    if(!o){ImGui::TextDisabled("Select an object to inspect.");return;}
    char name[128]={};o->name.copy(name,(std::min)(o->name.size(),sizeof(name)-1));
    if(ImGui::InputText("Name",name,sizeof(name))){o->name=name;}
    ImGui::TextDisabled("%s | ID %llu",ObjectTypeName(o->type),static_cast<unsigned long long>(o->id));
    ImGui::Checkbox("Active",&o->active);
    if(ImGui::CollapsingHeader("Transform",ImGuiTreeNodeFlags_DefaultOpen)){
        bool changed=false;
        changed|=ImGui::DragFloat3("Position",glm::value_ptr(o->transform.position),0.05f);
        changed|=ImGui::DragFloat3("Rotation",glm::value_ptr(o->transform.rotation),0.5f);
        changed|=ImGui::DragFloat3("Scale",glm::value_ptr(o->transform.scale),0.05f);
        if(changed) ImGui::SetItemDefaultFocus();
        if(ImGui::Button("Reset Transform",ImVec2(-1,25))){o->transform=Transform{};Logger::Info("Reset transform: "+o->name);}
    }
    if(ImGui::CollapsingHeader("Mesh Renderer"))ImGui::TextDisabled(o->type==SceneObjectType::Mesh?"Built-in cube mesh":"No mesh renderer.");
    if(ImGui::CollapsingHeader("Components"))ImGui::TextDisabled("Transform is editable; additional component types are not implemented yet.");
}
void DrawProjectBrowser() {
    EnsureProjectPaths();
    ImGui::TextDisabled("PROJECT"); ImGui::SameLine();
    ImGui::Text("%s",g_assetPath.string().c_str());
    if(ImGui::Button("Assets Root"))g_assetPath=g_projectPath/"Assets";
    ImGui::SameLine();
    if(ImGui::Button("New Folder")) {
        std::string folder="New Folder"; unsigned n=1;
        while(fs::exists(g_assetPath/folder))folder="New Folder "+std::to_string(n++);
        std::error_code ec;fs::create_directories(g_assetPath/folder,ec);
        if(ec){g_projectMessage="Create folder failed: "+ec.message();Logger::Error(g_projectMessage);}
        else {g_projectMessage="Created "+folder;Logger::Info(g_projectMessage);}
    }
    ImGui::SameLine(); ImGui::TextDisabled("%s",g_projectMessage.c_str());
    ImGui::Separator();
    ImGui::BeginChild("ProjectFiles",ImVec2(0,0),false);
    std::error_code ec;
    if(g_assetPath!=g_projectPath/"Assets" && ImGui::Selectable("..  (Parent directory)"))g_assetPath=g_assetPath.parent_path();
    std::vector<fs::directory_entry> entries;
    for(fs::directory_iterator it(g_assetPath,ec),end;!ec&&it!=end;it.increment(ec))entries.push_back(*it);
    std::sort(entries.begin(),entries.end(),[](const auto&a,const auto&b){
        std::error_code ea,eb;bool ad=a.is_directory(ea),bd=b.is_directory(eb);
        if(ad!=bd)return ad>bd;return a.path().filename().string()<b.path().filename().string();
    });
    if(ec)ImGui::TextColored(ImVec4(1,0.35f,0.3f,1),"Cannot read folder: %s",ec.message().c_str());
    for(const auto &entry:entries) {
        std::string name=entry.path().filename().string();std::error_code typeError;
        bool dir=entry.is_directory(typeError);
        std::string label=(dir?"[Folder]  ":"[File]    ")+name;
        if(ImGui::Selectable((label+"##"+entry.path().string()).c_str(),false) && dir)g_assetPath=entry.path();
        if(ImGui::IsItemHovered()&&!dir)ImGui::SetTooltip("%s",entry.path().string().c_str());
    }
    if(entries.empty()&&!ec)ImGui::TextDisabled("This folder is empty. Create a folder or add assets on disk.");
    ImGui::EndChild();
}
void DrawConsole() {
    ImGui::TextUnformatted("CONSOLE");
    ImGui::SameLine();ImGui::Checkbox("Info",&g_showInfo);ImGui::SameLine();ImGui::Checkbox("Warnings",&g_showWarnings);ImGui::SameLine();ImGui::Checkbox("Errors",&g_showErrors);
    ImGui::SameLine();ImGui::SetNextItemWidth(150);ImGui::InputTextWithHint("##ConsoleFilter","Filter logs",g_consoleFilter,sizeof(g_consoleFilter));
    ImGui::SameLine();ImGui::Checkbox("Auto-scroll",&g_consoleAutoScroll);
    ImGui::Separator();
    std::ifstream in(g_projectPath/"logs"/"SoulSpiderCore.log");
    std::vector<std::string> lines;std::string line;
    if(in)while(std::getline(in,line))lines.push_back(line);
    ImGui::BeginChild("ConsoleLogOutput",ImVec2(0,0),false);
    const std::size_t start=lines.size()>1000?lines.size()-1000:0;
    for(std::size_t i=start;i<lines.size();++i) {
        const std::string &s=lines[i];
        if(g_consoleFilter[0] && s.find(g_consoleFilter)==std::string::npos)continue;
        bool error=s.find("[ERROR]")!=std::string::npos||s.find("[CRITICAL]")!=std::string::npos;
        bool warning=s.find("[WARN]")!=std::string::npos;
        if((error&&!g_showErrors)||(warning&&!g_showWarnings)||(!error&&!warning&&!g_showInfo))continue;
        if(error)ImGui::TextColored(ImVec4(1.0f,0.38f,0.34f,1),"%s",s.c_str());
        else if(warning)ImGui::TextColored(ImVec4(1.0f,0.72f,0.28f,1),"%s",s.c_str());
        else ImGui::TextUnformatted(s.c_str());
    }
    if(g_consoleAutoScroll&&ImGui::GetScrollY()>=ImGui::GetScrollMaxY())ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
}
void DrawProjectAndConsole() {
    if(!ImGui::BeginTabBar("BottomTabs"))return;
    if(ImGui::BeginTabItem("Project")){DrawProjectBrowser();ImGui::EndTabItem();}
    if(ImGui::BeginTabItem("Console")){DrawConsole();ImGui::EndTabItem();}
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
    EnsureProjectPaths();
    float left=(std::min)(238.0f*dpi,w*0.25f),right=(std::min)(286.0f*dpi,w*0.28f);
    float top=68.0f*dpi,bottom=174.0f*dpi,content=(std::max)(100.0f,h-top-bottom);
    float viewportW=(std::max)(100.0f,w-left-right);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(10,8));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,1);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(7,6));

    ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(w,top),ImGuiCond_Always);
    if(ImGui::Begin("##TopWorkspace",nullptr,kPanelFlags|ImGuiWindowFlags_MenuBar)) {
        if(ImGui::BeginMenuBar()) {
            if(ImGui::BeginMenu("File")) {
                if(ImGui::MenuItem("New Scene")){scene=Scene{};Logger::Info("Created new scene");}
                if(ImGui::MenuItem("Save Scene","Ctrl+S")){fs::path p=g_assetPath/"Scenes"/"Scene.scene";if(SaveSceneFile(scene,p))Logger::Info("Saved scene: "+p.string());else Logger::Error("Failed to save scene: "+p.string());}
                if(ImGui::MenuItem("Load Scene")){fs::path p=g_assetPath/"Scenes"/"Scene.scene";if(!LoadSceneFile(scene,p))Logger::Error("Failed to load scene: "+p.string());}
                ImGui::Separator();ImGui::MenuItem("Exit",nullptr,false,false);ImGui::EndMenu();
            }
            if(ImGui::BeginMenu("Actions")) {
                if(ImGui::MenuItem("Create Empty"))scene.CreateObject("GameObject");
                if(ImGui::MenuItem("Create Cube"))scene.CreateObject("Cube",SceneObjectType::Mesh);
                if(ImGui::MenuItem("Copy Selected","Ctrl+C"))CopySelected(scene);
                if(ImGui::MenuItem("Paste","Ctrl+V",false,!g_clipboard.empty()))PasteClipboard(scene);
                if(ImGui::MenuItem("Clear Clipboard",nullptr,false,!g_clipboard.empty()))ClearClipboard();
                ImGui::TextDisabled("Clipboard: %.2f / %.2f MB",
                    static_cast<double>(g_clipboardBytes)/(1024.0*1024.0),
                    static_cast<double>(ClipboardMemoryLimitBytes())/(1024.0*1024.0));
                if(ImGui::MenuItem("Duplicate Selected","Ctrl+D")){CopySelected(scene);PasteClipboard(scene);}
                ImGui::Separator();
                if(ImGui::MenuItem("Delete Selected"))if(GameObject *o=scene.GetSelectedObject()){Logger::Info("Deleted object: "+o->name);scene.DestroyObject(o->id);}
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
        PickViewportObject(scene,ImVec2(mouse.x-left,mouse.y-top),viewportW,content,cameraPos,cameraFront,cameraUp);
    if(inViewport&&io.KeyCtrl&&io.MouseWheel!=0.0f)
        speed=glm::clamp(speed*std::pow(1.15f,io.MouseWheel),0.1f,2.0f);

    // Keyboard shortcuts are active only when the editor owns keyboard focus, never while typing in a field.
    if(io.KeyCtrl&&!io.WantTextInput) {
        if(ImGui::IsKeyPressed(ImGuiKey_C,false))CopySelected(scene);
        if(ImGui::IsKeyPressed(ImGuiKey_V,false))PasteClipboard(scene);
        if(ImGui::IsKeyPressed(ImGuiKey_D,false)){CopySelected(scene);PasteClipboard(scene);}
        if(ImGui::IsKeyPressed(ImGuiKey_S,false)){fs::path p=g_assetPath/"Scenes"/"Scene.scene";if(SaveSceneFile(scene,p))Logger::Info("Saved scene: "+p.string());else Logger::Error("Failed to save scene: "+p.string());}
    }
    ImGui::SetNextWindowPos(ImVec2(left,top),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(viewportW,content),ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0);
    if(ImGui::Begin("##SceneViewportOverlay",nullptr,kPanelFlags|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoInputs)) {
        ImGui::TextDisabled("SCENE VIEW");ImGui::SameLine();ImGui::TextDisabled("| Right Mouse: look | WASD: move | Shift: boost");
        ImGui::SetCursorPosY(content-28);ImGui::TextDisabled("Speed %.1fx | Ctrl + Wheel (0.1x - 2.0x)",speed);
    }ImGui::End();
    ImGui::PopStyleVar(4);
}
