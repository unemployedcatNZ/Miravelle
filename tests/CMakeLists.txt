add_executable(miravelle_tests
    main.cpp
    CharacterMotorTests.cpp
    PathfinderTests.cpp
    TextTests.cpp
    ExperienceTests.cpp
    NetTests.cpp
    GameTests.cpp
)

target_link_libraries(miravelle_tests PRIVATE Miravelle::Shared Miravelle::ServerCore)
miravelle_configure_target(miravelle_tests)

add_test(NAME miravelle_tests COMMAND miravelle_tests)
