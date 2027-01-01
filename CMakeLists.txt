cmake_minimum_required(VERSION 3.20)
project(SoulSpiderCore)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(SoulSpiderCore
 src/main.cpp
 src/core/engine.cpp
 src/core/time_step.cpp
 src/core/log.cpp
 src/render/dx12/dx12_backend.cpp
 src/render/dx12/renderer_dx12.cpp
 src/render/dx12/geometry_dx12.cpp
 src/systems/input_bridge.cpp
 src/systems/physics_bridge.cpp
 src/Physics.cpp
)
include_directories(${CMAKE_SOURCE_DIR}/libs/glfw/include ${CMAKE_SOURCE_DIR}/libs/bullet/src ${CMAKE_SOURCE_DIR}/libs/glm)
target_link_libraries(SoulSpiderCore d3d12 dxgi d3dcompiler
 ${CMAKE_SOURCE_DIR}/libs/glfw/lib-mingw-w64/libglfw3.a
 ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libBulletDynamics.a
 ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libBulletCollision.a
 ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libLinearMath.a
 opengl32)
