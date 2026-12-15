find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)

add_library(miravelle_engine STATIC
    src/Application.cpp
    src/Window.cpp
)
add_library(Miravelle::Engine ALIAS miravelle_engine)

target_include_directories(miravelle_engine PUBLIC include)
target_link_libraries(miravelle_engine
    PUBLIC
        Miravelle::Shared
        glad::glad
    PRIVATE
        SDL3::SDL3
)

miravelle_configure_target(miravelle_engine)
