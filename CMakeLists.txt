cmake_minimum_required(VERSION 3.20)
project(SoulSpiderCore)

set(CMAKE_CXX_STANDARD 17)

add_executable(SoulSpiderCore
    src/main.cpp
    src/Engine.cpp
    src/Physics.cpp
    src/Logger.cpp
)

include_directories(
    ${CMAKE_SOURCE_DIR}/libs/glfw/include
    ${CMAKE_SOURCE_DIR}/libs/bullet/src
    ${CMAKE_SOURCE_DIR}/libs/glm
)

target_link_libraries(SoulSpiderCore
    d3d12
    dxgi
    d3dcompiler
    ${CMAKE_SOURCE_DIR}/libs/glfw/lib-mingw-w64/libglfw3.a
    ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libBulletDynamics.a
    ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libBulletCollision.a
    ${CMAKE_SOURCE_DIR}/libs/bullet/build/lib/libLinearMath.a
    opengl32
)