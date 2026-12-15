add_executable(miravelle_server
    src/main.cpp
    src/WorldServer.cpp
)

target_link_libraries(miravelle_server PRIVATE
    Miravelle::Shared
)

set_target_properties(miravelle_server PROPERTIES OUTPUT_NAME "MiravelleServer")

miravelle_configure_target(miravelle_server)
