add_executable(miravelle_tests
    main.cpp
    CharacterMotorTests.cpp
    PathfinderTests.cpp
    TextTests.cpp
    ExperienceTests.cpp
    NetTests.cpp
    GameTests.cpp
    AccountTests.cpp
)

target_link_libraries(miravelle_tests PRIVATE Miravelle::Shared Miravelle::ServerCore Miravelle::LoginCore)
miravelle_configure_target(miravelle_tests)

add_test(NAME miravelle_tests COMMAND miravelle_tests)
