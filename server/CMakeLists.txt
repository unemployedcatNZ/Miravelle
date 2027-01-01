add_subdirectory(common)

# The world server's logic, as a library so the tests can run a real server too.
add_library(miravelle_server_core STATIC
    src/CharacterPersistence.cpp
    src/WorldSessions.cpp
    src/WorldGameplay.cpp
    src/WorldCommunity.cpp
    src/WorldTestCommands.cpp
    src/WorldGuard.cpp
    src/AntiCheat.cpp
    src/WorldReplication.cpp
    src/WorldServer.cpp
)
add_library(Miravelle::ServerCore ALIAS miravelle_server_core)
target_include_directories(miravelle_server_core PUBLIC src)
target_link_libraries(miravelle_server_core PUBLIC Miravelle::Shared Miravelle::ServerCommon)
miravelle_configure_target(miravelle_server_core)

add_executable(miravelle_server
    src/main.cpp
)

target_link_libraries(miravelle_server PRIVATE
    Miravelle::ServerCore
)

set_target_properties(miravelle_server PROPERTIES OUTPUT_NAME "MiravelleServer")

miravelle_configure_target(miravelle_server)
# On a developer's machine, --dev reads quests straight from the source folder, so edits show without a rebuild.
target_compile_definitions(miravelle_server PRIVATE MIRAVELLE_SOURCE_DATA="${CMAKE_SOURCE_DIR}/assets/data")

# The world's data (solid shapes and trees, exported by the client) goes next to the server, on every build.
add_custom_target(miravelle_world_data ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets/world ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets/world
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets/data ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets/data
    COMMENT "Copying world data"
)
add_dependencies(miravelle_server miravelle_world_data)

# The login server: accounts, characters and tickets into the world.
add_library(miravelle_login_core STATIC
    login/LoginServer.cpp
)
add_library(Miravelle::LoginCore ALIAS miravelle_login_core)
target_include_directories(miravelle_login_core PUBLIC login)
target_link_libraries(miravelle_login_core PUBLIC Miravelle::ServerCommon)
miravelle_configure_target(miravelle_login_core)

add_executable(miravelle_login login/main.cpp)
target_link_libraries(miravelle_login PRIVATE Miravelle::LoginCore)
set_target_properties(miravelle_login PROPERTIES OUTPUT_NAME "MiravelleLogin")
miravelle_configure_target(miravelle_login)
target_compile_definitions(miravelle_login PRIVATE MIRAVELLE_SOURCE_DATA="${CMAKE_SOURCE_DIR}/assets/data")
add_dependencies(miravelle_login miravelle_world_data)
