find_package(SDL3 CONFIG REQUIRED)

add_executable(miravelle_client
    src/main.cpp
    src/MiravelleClient.cpp
)

target_link_libraries(miravelle_client PRIVATE
    Miravelle::Engine
    SDL3::SDL3
)

set_target_properties(miravelle_client PROPERTIES OUTPUT_NAME "Miravelle")

miravelle_configure_target(miravelle_client)
