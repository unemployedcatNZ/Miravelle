find_package(nlohmann_json CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(Stb REQUIRED)

add_library(miravelle_engine STATIC
    src/Application.cpp
    src/ClientProfile.cpp
    src/Window.cpp
    src/FlyCamera.cpp
    src/OrbitCamera.cpp
    src/render/Shader.cpp
    src/render/Mesh.cpp
    src/render/MeshBuilder.cpp
    src/render/MeshChunks.cpp
    src/render/Renderer.cpp
    src/render/ParticleDrawing.cpp
    src/render/PostProcessing.cpp
    src/render/RenderTarget.cpp
    src/render/Picture.cpp
    src/ui/Canvas.cpp
    src/ui/Font.cpp
    src/ui/Minimap.cpp
    src/ui/WorldMap.cpp
    src/ui/WorldMapInput.cpp
    src/ui/WorldMapDrawing.cpp
)
add_library(Miravelle::Engine ALIAS miravelle_engine)

target_include_directories(miravelle_engine PUBLIC include)
target_include_directories(miravelle_engine SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(miravelle_engine
    PUBLIC
        Miravelle::Shared
        glad::glad
        glm::glm
    PRIVATE
        SDL3::SDL3
        nlohmann_json::nlohmann_json
)
target_compile_definitions(miravelle_engine PUBLIC
    GLM_FORCE_SILENT_WARNINGS
)

miravelle_configure_target(miravelle_engine)
