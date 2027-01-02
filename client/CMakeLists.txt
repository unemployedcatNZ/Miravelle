find_package(SDL3 CONFIG REQUIRED)

# Generate once per terrain build, independently of the desktop-only scene exporter.
add_executable(miravelle_bake_ground src/world/BakeGround.cpp)
target_link_libraries(miravelle_bake_ground PRIVATE Miravelle::Shared)
miravelle_configure_target(miravelle_bake_ground)
set(ground_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets/world")
add_custom_command(OUTPUT "${ground_dir}/ground.heights"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ground_dir}"
    COMMAND miravelle_bake_ground assets/world/ground.heights.tmp
    COMMAND ${CMAKE_COMMAND} -E rename "${ground_dir}/ground.heights.tmp" "${ground_dir}/ground.heights"
    WORKING_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
    DEPENDS miravelle_bake_ground
    COMMENT "Baking world ground heights"
    VERBATIM
)
add_custom_target(miravelle_ground_asset DEPENDS "${ground_dir}/ground.heights")

add_executable(miravelle_client
    src/main.cpp
    src/Diagnostics.cpp
    src/app/MiravelleClient.cpp
    src/app/Rendering.cpp
    src/app/Lands.cpp
    src/app/Loading.cpp
    src/app/Input.cpp
    src/app/Picking.cpp
    src/app/NpcCast.cpp
    src/app/Npcs.cpp
    src/app/NpcLives.cpp
    src/app/NpcChatter.cpp
    src/app/Navigation.cpp
    src/app/PlayerControl.cpp
    src/app/Hud.cpp
    src/app/Announcements.cpp
    src/app/Chat.cpp
    src/app/Reports.cpp
    src/app/Windows.cpp
    src/app/HudEditor.cpp
    src/app/Items.cpp
    src/app/Bank.cpp
    src/app/Gathering.cpp
    src/app/Gates.cpp
    src/app/Smelting.cpp
    src/app/Fishing.cpp
    src/app/Cooking.cpp
    src/app/Examining.cpp
    src/app/GameEvents.cpp
    src/app/Portraits.cpp
    src/app/Creatures.cpp
    src/app/Targeting.cpp
    src/app/Cursors.cpp
    src/app/CombatActions.cpp
    src/app/Looting.cpp
    src/app/CombatHud.cpp
    src/app/SpellEffects.cpp
    src/app/SpellLooks.cpp
    src/app/WorldParticles.cpp
    src/app/Connection.cpp
    src/app/AccountFlow.cpp
    src/app/OtherPlayers.cpp
    src/app/WorldExport.cpp
    src/app/CreatureLooks.cpp
    src/player/CharacterModel.cpp
    src/player/CharacterBody.cpp
    src/player/CharacterPoses.cpp
    src/player/CharacterShapes.cpp
    src/player/ClassOutfits.cpp
    src/npc/NpcProps.cpp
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
    src/audio/MusicScores.cpp
    src/audio/SoundEffects.cpp
    src/audio/SkillSounds.cpp
    src/world/velthymyr/HeroesGuild.cpp
    src/world/mainland/Mainland.cpp
    src/world/mainland/BrightwaterBuildings.cpp
    src/world/mainland/Brightwater.cpp
    src/world/mainland/KingsreachGraveyard.cpp
    src/world/mainland/Kingsreach.cpp
    src/world/mainland/CityWall.cpp
    src/world/mainland/Countryside.cpp
    src/world/mainland/RoyalCastle.cpp
    src/world/mainland/CityHouses.cpp
    src/world/mainland/Cathedral.cpp
    src/world/mainland/CityParks.cpp
    src/world/mainland/Mills.cpp
    src/world/mainland/Barracks.cpp
    src/world/mainland/Whisperwood.cpp
    src/world/mainland/HiddenGuild.cpp
    src/world/mainland/Gloamhollow.cpp
    src/world/mainland/Thornfield.cpp
    src/world/mainland/Dreadwood.cpp
    src/world/mainland/Dreadmere.cpp
    src/world/mainland/DreadmereBuildings.cpp
    src/world/mainland/WoodParts.cpp
    src/world/mainland/RogueCamp.cpp
    src/world/mainland/Westmoor.cpp
    src/world/mainland/CastleVesperrath.cpp
    src/world/mainland/Bats.cpp
    src/world/mainland/Hospital.cpp
    src/world/mainland/HospitalGrounds.cpp
    src/world/mainland/Dawnwatch.cpp
    src/world/mainland/DawnwatchChurch.cpp
    src/world/mainland/Lastsong.cpp
    src/world/mainland/LastsongTheatre.cpp
    src/world/mainland/LastsongStage.cpp
    src/world/mainland/Wilds.cpp
    src/world/mainland/DawnDowns.cpp
    src/world/mainland/Emberwood.cpp
    src/world/mainland/RedstoneReach.cpp
    src/world/mainland/ToadstoolRing.cpp
    src/world/mainland/SteamingSteps.cpp
    src/world/mainland/Stormcrown.cpp
    src/world/mainland/Silvermere.cpp
    src/world/mainland/LavenderVale.cpp
    src/world/mainland/GiantsOrgan.cpp
    src/world/DayNight.cpp
    src/ui/SkillsWindow.cpp
    src/ui/CharacterWindow.cpp
    src/ui/Icons.cpp
    src/ui/Art.cpp
    src/ui/Theme.cpp
    src/ui/LoadingScreen.cpp
    src/world/objects/ChoppableTree.cpp
    src/world/objects/MineableRock.cpp
    src/world/velthymyr/Smelter.cpp
    src/world/objects/Pigs.cpp
    src/world/velthymyr/Monastery.cpp
    src/world/props/Furnishings.cpp
    src/world/velthymyr/Mine.cpp


    src/world/objects/GateModel.cpp



    src/world/Particles.cpp
    src/world/Weather.cpp
    src/net/NetSession.cpp
    src/net/LoginSession.cpp
    src/net/KnownServers.cpp
    src/ui/AccountScreen.cpp
    src/ui/AccountScreenDrawing.cpp
    src/ui/SettingsWindow.cpp
    src/settings/GameSettings.cpp
    src/world/props/PropBuilder.cpp
    src/world/props/Shoreline.cpp
    src/world/props/Fortifications.cpp
    src/world/props/Clutter.cpp
    src/world/props/Cottages.cpp
    src/world/props/Chapel.cpp
    src/world/props/VillageYard.cpp
    src/world/props/Trees.cpp
    src/world/velthymyr/TutorialCastle.cpp
    src/world/velthymyr/IslandTerrain.cpp
    src/world/velthymyr/Castle.cpp
    src/world/velthymyr/Battlefield.cpp
    src/world/velthymyr/Village.cpp
    src/world/velthymyr/Woodland.cpp
    src/world/velthymyr/Hill.cpp
    src/world/velthymyr/GuildHeadland.cpp
    src/world/velthymyr/IslandLighting.cpp
    src/world/velthymyr/BurnedIsland.cpp
    src/world/velthymyr/WizardTower.cpp
    src/world/velthymyr/Lake.cpp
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
add_dependencies(miravelle_client miravelle_ground_asset)
# On a developer's machine, quests are read straight from the source folder, so edits show without a rebuild.
target_compile_definitions(miravelle_client PRIVATE MIRAVELLE_SOURCE_DATA="${CMAKE_SOURCE_DIR}/assets/data")

# Game assets (fonts and so on) are copied next to the executable after every build.
add_custom_command(TARGET miravelle_client POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:miravelle_client>/assets
    COMMENT "Copying game assets"
)
