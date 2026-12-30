find_package(spdlog CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(unofficial-enet CONFIG REQUIRED)
find_package(unofficial-sodium CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_library(miravelle_shared STATIC
    src/Log.cpp
    src/world/CollisionWorld.cpp
    src/world/Gates.cpp
    src/world/Weather.cpp
    src/world/CharacterMotor.cpp
    src/world/Pathfinder.cpp
    src/world/TutorialTerrain.cpp
    src/world/MainlandTerrain.cpp
    src/text/TextField.cpp
    src/text/TextSearch.cpp
    src/progression/Experience.cpp
    src/game/Inventory.cpp
    src/game/ItemTransfers.cpp
    src/game/Market.cpp
    src/game/Content.cpp
    src/game/Game.cpp
    src/game/Combat.cpp
    src/game/Chat.cpp
    src/game/Reports.cpp
    src/game/Accounts.cpp
    src/net/Protocol.cpp
    src/net/Transport.cpp
    src/net/Movement.cpp
    src/net/Interpolation.cpp
    src/net/Interest.cpp
)
add_library(Miravelle::Shared ALIAS miravelle_shared)

target_include_directories(miravelle_shared PUBLIC include)
if(MIRAVELLE_ASAN)
    # MSVC requires consistent STL annotations across linked C++ objects.
    # vcpkg's header-only spdlog still links compiled fmt by default.
    set_property(TARGET spdlog::spdlog_header_only PROPERTY INTERFACE_LINK_LIBRARIES "Threads::Threads;fmt::fmt-header-only")
    target_link_libraries(miravelle_shared PUBLIC spdlog::spdlog_header_only)
else()
    target_link_libraries(miravelle_shared PUBLIC spdlog::spdlog)
endif()
target_link_libraries(miravelle_shared PUBLIC glm::glm PRIVATE unofficial::enet::enet unofficial-sodium::sodium nlohmann_json::nlohmann_json)
if(WIN32)
    target_link_libraries(miravelle_shared PRIVATE ws2_32 winmm)
endif()
target_compile_definitions(miravelle_shared PUBLIC
    MIRAVELLE_VERSION="${PROJECT_VERSION}"
    GLM_FORCE_SILENT_WARNINGS
)

miravelle_configure_target(miravelle_shared)
