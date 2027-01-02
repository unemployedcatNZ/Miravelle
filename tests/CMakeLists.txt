add_executable(miravelle_tests
    main.cpp
    DiagnosticsTests.cpp
    ../client/src/Diagnostics.cpp
    CharacterMotorTests.cpp
    CharacterPersistenceTests.cpp
    MeshBuilderTests.cpp
    LayoutTests.cpp
    ../client/src/settings/GameSettings.cpp
    PathfinderTests.cpp
    WildsTests.cpp
    GroundHeightsTests.cpp
    TextTests.cpp
    ExperienceTests.cpp
    ServerTimingTests.cpp
    MessageTests.cpp
    PredictionTests.cpp
    ReplicationTests.cpp
    ConnectionTests.cpp
    ProtocolTests.cpp
    ReconnectTests.cpp
    ../client/src/net/NetSession.cpp
    ../client/src/net/KnownServers.cpp
    QuestTests.cpp
    ItemTests.cpp
    GatheringTests.cpp
    TextRuleTests.cpp
    GameServerTests.cpp
    QuestJourneyTests.cpp
    GameplaySessionTests.cpp
    RoutineTests.cpp
    WeatherTests.cpp
    ../client/src/world/Weather.cpp
    ContentTests.cpp
    CombatTests.cpp
    ClassTests.cpp
    StatsTests.cpp
    AccountScreenTests.cpp
    LoginTests.cpp
    StoreTests.cpp
    AccountSessionTests.cpp
    DatabaseOutageChecks.cpp
    BackupCheck.cpp
    AntiCheatTests.cpp
    ChatBoxTests.cpp
    ../client/src/ui/ChatBox.cpp
    ../client/src/ui/Art.cpp
    ../client/src/ui/Theme.cpp
    ../client/src/ui/AccountScreen.cpp
    ../client/src/ui/AccountScreenDrawing.cpp
)

find_package(SDL3 CONFIG REQUIRED)
target_include_directories(miravelle_tests PRIVATE ../client/src)
set_source_files_properties(../client/src/Diagnostics.cpp PROPERTIES COMPILE_DEFINITIONS "MIRAVELLE_BUILD_CONFIG=\"$<CONFIG>\"")
target_link_libraries(miravelle_tests PRIVATE SDL3::SDL3 Miravelle::Engine Miravelle::Shared Miravelle::ServerCore Miravelle::LoginCore)
miravelle_configure_target(miravelle_tests)
add_dependencies(miravelle_tests miravelle_ground_asset)
set_source_files_properties(GroundHeightsTests.cpp PROPERTIES
    COMPILE_DEFINITIONS "MV_GROUND_FILE=\"${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets/world/ground.heights\"")
# The tests play the real quests, straight from the source folder.
target_compile_definitions(miravelle_tests PRIVATE MV_DATA_DIR="${CMAKE_SOURCE_DIR}/assets/data" MV_WORLD_FILE="${CMAKE_SOURCE_DIR}/assets/world/velthymyr.collision")

add_test(NAME miravelle_tests COMMAND miravelle_tests)

# Separate rendering checks. The ordinary suite does not need a graphics context.
find_package(Stb REQUIRED)
add_executable(miravelle_ui_preview EXCLUDE_FROM_ALL
    UiPreview.cpp
    UiCompare.cpp
    ../client/src/ui/Hud.cpp
    ../client/src/ui/MenuBar.cpp
    ../client/src/Diagnostics.cpp
    ../client/src/ui/AccountScreen.cpp
    ../client/src/ui/AccountScreenDrawing.cpp
    ../client/src/ui/BagWindow.cpp
    ../client/src/ui/DialogueBox.cpp
    ../client/src/ui/Icons.cpp
    ../client/src/ui/Art.cpp
    ../client/src/ui/Theme.cpp
    ../client/src/ui/LoadingScreen.cpp
    ../client/src/ui/QuestJournal.cpp
    ../client/src/ui/SettingsWindow.cpp
    ../client/src/ui/SidePanel.cpp
)
target_include_directories(miravelle_ui_preview PRIVATE ../client/src)
target_include_directories(miravelle_ui_preview SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_compile_definitions(miravelle_ui_preview PRIVATE MV_PREVIEW_ASSETS="${CMAKE_SOURCE_DIR}/assets/")
target_link_libraries(miravelle_ui_preview PRIVATE SDL3::SDL3 Miravelle::Engine)
miravelle_configure_target(miravelle_ui_preview)

# Explicit opt-in. The load driver needs a fresh database and is never part of ordinary CTest.
add_executable(miravelle_load EXCLUDE_FROM_ALL LoadTest.cpp)
target_link_libraries(miravelle_load PRIVATE Miravelle::ServerCore)
target_compile_definitions(miravelle_load PRIVATE MV_ASSETS="${CMAKE_SOURCE_DIR}/assets")
miravelle_configure_target(miravelle_load)

# Optional CPU benchmark using the same collision export as the route tests.
add_executable(miravelle_routes EXCLUDE_FROM_ALL RouteBenchmark.cpp)
target_link_libraries(miravelle_routes PRIVATE Miravelle::Shared)
target_compile_definitions(miravelle_routes PRIVATE MV_WORLD_FILE="${CMAKE_SOURCE_DIR}/assets/world/velthymyr.collision")
miravelle_configure_target(miravelle_routes)
