find_package(SDL3 CONFIG REQUIRED)

add_executable(miravelle_client
    src/main.cpp
    src/Diagnostics.cpp
    src/MiravelleClient.cpp
    src/player/CharacterModel.cpp
    src/player/ClickMarker.cpp
    src/player/WaypointMarker.cpp
    src/ui/DialogueBox.cpp
    src/ui/ChatBox.cpp
    src/ui/ReportWindow.cpp
    src/ui/LogoutMenu.cpp
    src/ui/StaffReportsWindow.cpp
    src/ui/QuestJournal.cpp
    src/ui/MenuBar.cpp
    src/ui/Hud.cpp
    src/ui/SidePanel.cpp
    src/ui/BagWindow.cpp
    src/ui/BankWindow.cpp
    src/ui/LootWindow.cpp
    src/audio/Music.cpp
    src/audio/SoundEffects.cpp
    src/world/HeroesGuild.cpp
    src/world/Mainland.cpp
    src/world/CityBuildings.cpp
    src/world/Whisperwood.cpp
    src/world/RogueCamp.cpp
    src/world/Westmoor.cpp
    src/world/Hospital.cpp
    src/world/Dawnwatch.cpp
    src/world/DayNight.cpp
    src/ui/SkillsWindow.cpp
    src/ui/CharacterWindow.cpp
    src/ui/Icons.cpp
    src/world/ChoppableTree.cpp
    src/world/MineableRock.cpp
    src/world/Smelter.cpp
    src/world/Pigs.cpp
    src/world/Monastery.cpp
    src/world/Mine.cpp
    src/MiravelleClientCombat.cpp
    src/MiravelleClientCombatActions.cpp
    src/world/GateModel.cpp
    src/MiravelleClientGathering.cpp
    src/MiravelleClientNetwork.cpp
    src/MiravelleClientParticles.cpp
    src/world/Particles.cpp
    src/world/Weather.cpp
    src/net/NetSession.cpp
    src/net/LoginSession.cpp
    src/net/KnownServers.cpp
    src/ui/AccountScreen.cpp
    src/ui/SettingsWindow.cpp
    src/settings/GameSettings.cpp
    src/world/PropBuilder.cpp
    src/world/TutorialCastle.cpp
    src/world/WizardTower.cpp
    src/world/Lake.cpp
)
# The logo, as the program's icon (drawn by scripts/make_logo.py).
if(WIN32)
    target_sources(miravelle_client PRIVATE resources/miravelle.rc)
endif()

target_include_directories(miravelle_client PRIVATE src)
set_source_files_properties(src/Diagnostics.cpp PROPERTIES COMPILE_DEFINITIONS "MIRAVELLE_BUILD_CONFIG=\"$<CONFIG>\"")
find_package(Stb REQUIRED)
target_include_directories(miravelle_client SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(miravelle_client PRIVATE
    Miravelle::Engine
    SDL3::SDL3
)

set_target_properties(miravelle_client PROPERTIES OUTPUT_NAME "Miravelle")

miravelle_configure_target(miravelle_client)
# On a developer's machine, quests are read straight from the source folder, so edits show without a rebuild.
target_compile_definitions(miravelle_client PRIVATE MIRAVELLE_SOURCE_DATA="${CMAKE_SOURCE_DIR}/assets/data")

# Game assets (fonts and so on) are copied next to the executable after every build.
add_custom_command(TARGET miravelle_client POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:miravelle_client>/assets
    COMMENT "Copying game assets"
)
