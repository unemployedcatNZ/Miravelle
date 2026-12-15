# The world server's logic, as a library so the tests can run a real server too.
add_library(miravelle_server_core STATIC
    src/WorldServer.cpp
)
add_library(Miravelle::ServerCore ALIAS miravelle_server_core)
target_include_directories(miravelle_server_core PUBLIC src)
target_link_libraries(miravelle_server_core PUBLIC Miravelle::Shared)
miravelle_configure_target(miravelle_server_core)

add_executable(miravelle_server
    src/main.cpp
)

target_link_libraries(miravelle_server PRIVATE
    Miravelle::ServerCore
)

set_target_properties(miravelle_server PROPERTIES OUTPUT_NAME "MiravelleServer")

miravelle_configure_target(miravelle_server)

# The world's solid shapes (exported by the client) go next to the server too.
add_custom_command(TARGET miravelle_server POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets/world $<TARGET_FILE_DIR:miravelle_server>/assets/world
    COMMENT "Copying world data"
)
