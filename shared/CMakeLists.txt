find_package(spdlog CONFIG REQUIRED)

add_library(miravelle_shared STATIC
    src/Log.cpp
)
add_library(Miravelle::Shared ALIAS miravelle_shared)

target_include_directories(miravelle_shared PUBLIC include)
target_link_libraries(miravelle_shared PUBLIC spdlog::spdlog)
target_compile_definitions(miravelle_shared PUBLIC
    MIRAVELLE_VERSION="${PROJECT_VERSION}"
)

miravelle_configure_target(miravelle_shared)
