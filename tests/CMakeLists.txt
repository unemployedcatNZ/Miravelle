add_executable(miravelle_tests
    main.cpp
    CharacterMotorTests.cpp
    PathfinderTests.cpp
    TextTests.cpp
    ExperienceTests.cpp
    NetTests.cpp
    GameTests.cpp
    ContentTests.cpp
    CombatTests.cpp
    AccountTests.cpp
)

target_link_libraries(miravelle_tests PRIVATE Miravelle::Shared Miravelle::ServerCore Miravelle::LoginCore)
miravelle_configure_target(miravelle_tests)
# The tests play the real quests, straight from the source folder.
target_compile_definitions(miravelle_tests PRIVATE MV_DATA_DIR="${CMAKE_SOURCE_DIR}/assets/data" MV_WORLD_FILE="${CMAKE_SOURCE_DIR}/assets/world/velthymyr.collision")

add_test(NAME miravelle_tests COMMAND miravelle_tests)
