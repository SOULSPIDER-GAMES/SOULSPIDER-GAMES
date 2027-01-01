cmake_minimum_required(VERSION 3.20)
project(SoulSpiderCore)

include(FetchContent)
FetchContent_Declare(
    dear_imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.90.9
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(dear_imgui)
if(NOT dear_imgui_POPULATED)
    FetchContent_Populate(dear_imgui)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(SoulSpiderCore
 src/main.cpp
 src/core/engine.cpp
 src/core/time_step.cpp
 src/core/log.cpp
 src/scene/scene.cpp
 src/editor/editor_ui.cpp
 src/render/dx12/dx12_backend.cpp
 src/render/dx12/renderer_dx12.cpp
 src/render/dx12/geometry_dx12.cpp
 src/systems/input_bridge.cpp
 src/systems/physics_bridge.cpp
 src/Physics.cpp
 ${dear_imgui_SOURCE_DIR}/imgui.cpp
 ${dear_imgui_SOURCE_DIR}/imgui_draw.cpp
 ${dear_imgui_SOURCE_DIR}/imgui_tables.cpp
 ${dear_imgui_SOURCE_DIR}/imgui_widgets.cpp
 ${dear_imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
 ${dear_imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp
)
include_directories(${dear_imgui_SOURCE_DIR} ${dear_imgui_SOURCE_DIR}/backends ${CMAKE_SOURCE_DIR}/libs/glfw/include ${CMAKE_SOURCE_DIR}/libs/bullet/src ${CMAKE_SOURCE_DIR}/libs/glm)
target_link_libraries(SoulSpiderCore d3d12 dxgi d3dcompiler dwmapi
 ${CMAKE_SOURCE_DIR}/libs/glfw/lib-mingw-w64/libglfw3.a
 ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libBulletDynamics.a
 ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libBulletCollision.a
 ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libLinearMath.a
 opengl32)
