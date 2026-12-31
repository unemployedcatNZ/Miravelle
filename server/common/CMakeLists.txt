# Code every server shares: settings, the database and the account/character store.
find_package(PostgreSQL REQUIRED)
find_package(unofficial-sodium CONFIG REQUIRED)

add_library(miravelle_server_common STATIC
    ServerSettings.cpp
    Database.cpp
    store/Migrations.cpp
    store/Accounts.cpp
    store/Characters.cpp
    store/Tickets.cpp
    store/SavedItems.cpp
    store/CharacterLoading.cpp
    store/CharacterSaving.cpp
    store/Community.cpp
    store/Prices.cpp
    store/Discipline.cpp
    SaveJournal.cpp
)
add_library(Miravelle::ServerCommon ALIAS miravelle_server_common)
target_include_directories(miravelle_server_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(miravelle_server_common PUBLIC Miravelle::Shared PostgreSQL::PostgreSQL PRIVATE unofficial-sodium::sodium)
miravelle_configure_target(miravelle_server_common)
