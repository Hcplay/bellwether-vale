cmake_minimum_required(VERSION 3.22.1)

project("darkfantasy_psx" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(
    darkfantasy_psx
    SHARED
    Engine.cpp
    Renderer.cpp
    SpriteAtlas.cpp
    Shader.cpp
    TextureLoader.cpp
    MeshBuilder.cpp
    CastleLevel.cpp
    ValeLevel.cpp
    ValeQuest.cpp
    Terrain.cpp
    MeshAssetLoader.cpp
    ProjectileSystem.cpp
    EnemyRoster.cpp
    MissionSystem.cpp
    KnightModel.cpp
    KnightAI.cpp
    PlayerSword.cpp
    PhysicsWorld.cpp
    JniBridge.cpp
)

target_include_directories(
    darkfantasy_psx
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(
    darkfantasy_psx
    PRIVATE
    GL_GLEXT_PROTOTYPES
)

target_link_libraries(
    darkfantasy_psx
    PRIVATE
    GLESv3
    EGL
    android
    log
    m
)
