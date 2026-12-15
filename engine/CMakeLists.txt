find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

add_library(miravelle_engine STATIC
    src/Application.cpp
    src/Window.cpp
    src/FlyCamera.cpp
    src/OrbitCamera.cpp
    src/render/Shader.cpp
    src/render/Mesh.cpp
    src/render/MeshBuilder.cpp
    src/render/Renderer.cpp
    src/ui/Minimap.cpp
)
add_library(Miravelle::Engine ALIAS miravelle_engine)

target_include_directories(miravelle_engine PUBLIC include)
target_link_libraries(miravelle_engine
    PUBLIC
        Miravelle::Shared
        glad::glad
        glm::glm
    PRIVATE
        SDL3::SDL3
)
target_compile_definitions(miravelle_engine PUBLIC
    GLM_FORCE_SILENT_WARNINGS
)

miravelle_configure_target(miravelle_engine)
