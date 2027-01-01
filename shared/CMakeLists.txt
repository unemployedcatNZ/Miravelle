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
    src/world/GroundHeights.cpp
    src/world/MainlandTerrain.cpp
    src/world/MainlandWilds.cpp
    src/world/MainlandWildsColor.cpp
    src/text/TextField.cpp
    src/text/TextSearch.cpp
    src/progression/Experience.cpp
    src/game/Inventory.cpp
    src/game/ItemTransfers.cpp
    src/game/Market.cpp
    src/game/Content.cpp
    src/game/content/QuestParser.cpp
    src/game/content/CreatureParser.cpp
    src/game/content/ItemParser.cpp
    src/game/content/RoutineParser.cpp
    src/game/content/ContentChecks.cpp
    src/game/content/ContentHash.cpp
    src/game/Character.cpp
    src/game/Progression.cpp
    src/game/StorageAccess.cpp
    src/game/GroundItems.cpp
    src/game/Gear.cpp
    src/game/QuestProgress.cpp
    src/game/NpcRoster.cpp
    src/game/Routines.cpp
    src/game/RouteBaking.cpp
    src/game/StoryPhases.cpp
    src/game/Conversations.cpp
    src/game/Trees.cpp
    src/game/Chopping.cpp
    src/game/Smelting.cpp
    src/game/Fishing.cpp
    src/game/Cooking.cpp
    src/game/Examining.cpp
    src/game/DevSetup.cpp
    src/game/CreatureSpawns.cpp
    src/game/Classes.cpp
    src/game/Spells.cpp
    src/game/SpellCasting.cpp
    src/game/Stats.cpp
    src/game/CombatStats.cpp
    src/game/Combat.cpp
    src/game/CombatSimulation.cpp
    src/game/Loot.cpp
    src/game/Chat.cpp
    src/game/Reports.cpp
    src/game/Accounts.cpp
    src/net/protocol/Common.cpp
    src/net/protocol/Session.cpp
    src/net/protocol/Movement.cpp
    src/net/protocol/Accounts.cpp
    src/net/protocol/Items.cpp
    src/net/protocol/World.cpp
    src/net/protocol/Combat.cpp
    src/net/protocol/Community.cpp
    src/net/protocol/Activities.cpp
    src/net/protocol/Progress.cpp
    src/net/ServerIdentity.cpp
    src/net/NetServer.cpp
    src/net/NetClient.cpp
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
