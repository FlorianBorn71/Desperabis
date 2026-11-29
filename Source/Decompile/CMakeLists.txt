cmake_minimum_required(VERSION 3.20)
project(DesperabisRecovery LANGUAGES CXX)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER "CMake")

include(TestBigEndian)
test_big_endian(RECOVERY_BIG_ENDIAN)
if(RECOVERY_BIG_ENDIAN)
    message(FATAL_ERROR "The original DOS object layout requires a little-endian host.")
endif()

add_library(behavior-recovery STATIC
    Scaffold/GameEnums.h
    Scaffold/GameContext.h
    Scaffold/GameContext.cpp
    Scaffold/GameRuntime.h
    Scaffold/ApplicationFlow.h
    Scaffold/ApplicationFlow.cpp
    Scaffold/GameSettings.cpp
    Scaffold/GameSettings.h
    Scaffold/Cutscene.cpp
    Scaffold/StoryBook.cpp
    Scaffold/StringResources.cpp
    Scaffold/StringResources.h
    Scaffold/SaveGame.cpp
    Scaffold/SaveGame.h
    Scaffold/BehaviorDispatch.cpp
    Scaffold/CollisionMap.cpp
    Scaffold/Heightfield.cpp
    Scaffold/Lighting.cpp
    Scaffold/Door.cpp
    Scaffold/GameMath.cpp
    Scaffold/BehaviorHandlers.cpp
    Scaffold/EnemyBehaviors.cpp
    Scaffold/DragonBehaviors.cpp
    Scaffold/ModelAnchors.cpp
    Scaffold/WeatherBehaviors.cpp
    Scaffold/WeaponPresentation.cpp
    Scaffold/ObjectInteraction.cpp
    Scaffold/PlayerInteraction.cpp
)
target_include_directories(behavior-recovery PUBLIC Scaffold)
set(JSON_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/../packages/nlohmann.json.3.12.0/build/native/include")
if(NOT EXISTS "${JSON_INCLUDE}/nlohmann/json.hpp")
    message(FATAL_ERROR "Restore dependencies from the repository root: nuget restore Source\\packages.config -PackagesDirectory Source\\packages -NonInteractive")
endif()
target_include_directories(behavior-recovery SYSTEM PRIVATE "${JSON_INCLUDE}")
configure_file("../NewRenderer/AdditionalAssets/Strings.json" "Localization/strings.json" COPYONLY)
target_compile_features(behavior-recovery PUBLIC cxx_std_17)
add_library(Desperabis::GameCore ALIAS behavior-recovery)
set_target_properties(behavior-recovery PROPERTIES OUTPUT_NAME Desperabis-GameCore)

add_executable(desperabis-recovery Scaffold/Main.cpp)
target_link_libraries(desperabis-recovery PRIVATE behavior-recovery)

include(CTest)
foreach(target Continuous Experimental Nightly NightlyMemoryCheck)
    if(TARGET ${target})
        set_target_properties(${target} PROPERTIES FOLDER "CMake/CTest")
    endif()
endforeach()
if(BUILD_TESTING)
    add_executable(castle-puzzle-tests Scaffold/CastlePuzzleTests.cpp)
    target_link_libraries(castle-puzzle-tests PRIVATE Desperabis::GameCore)
    add_test(NAME castle-puzzles COMMAND castle-puzzle-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(mercury-lamp-tests Scaffold/MercuryLampTests.cpp)
    target_link_libraries(mercury-lamp-tests PRIVATE Desperabis::GameCore)
    add_test(NAME mercury-lamp-gameplay COMMAND mercury-lamp-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(rooftop-tests Scaffold/RooftopTests.cpp)
    target_link_libraries(rooftop-tests PRIVATE Desperabis::GameCore)
    add_test(NAME rooftop-gameplay COMMAND rooftop-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(mansion-tests Scaffold/MansionTests.cpp)
    target_link_libraries(mansion-tests PRIVATE Desperabis::GameCore)
    add_test(NAME mansion-gameplay COMMAND mansion-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(submarine-tests Scaffold/SubmarineTests.cpp)
    target_link_libraries(submarine-tests PRIVATE Desperabis::GameCore)
    add_test(NAME submarine-gameplay COMMAND submarine-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(machine-level-tests Scaffold/MachineLevelTests.cpp)
    target_link_libraries(machine-level-tests PRIVATE Desperabis::GameCore)
    add_test(NAME machine-level-gameplay COMMAND machine-level-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(park-tests Scaffold/ParkTests.cpp)
    target_link_libraries(park-tests PRIVATE Desperabis::GameCore)
    add_test(NAME park-gameplay COMMAND park-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    foreach(policy debug release)
        add_executable(diagnostics-${policy}-tests Scaffold/DiagnosticsTests.cpp)
        target_compile_features(diagnostics-${policy}-tests PRIVATE cxx_std_17)
        if(policy STREQUAL "release")
            target_compile_definitions(diagnostics-${policy}-tests PRIVATE NDEBUG)
        elseif(MSVC)
            target_compile_options(diagnostics-${policy}-tests PRIVATE /UNDEBUG)
        else()
            target_compile_options(diagnostics-${policy}-tests PRIVATE -UNDEBUG)
        endif()
        add_test(NAME diagnostics-${policy} COMMAND diagnostics-${policy}-tests)
    endforeach()
    add_executable(final-level-tests Scaffold/FinalLevelTests.cpp)
    target_link_libraries(final-level-tests PRIVATE Desperabis::GameCore)
    add_test(NAME final-level-and-ending COMMAND final-level-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(cutscene-tests Scaffold/CutsceneTests.cpp)
    target_link_libraries(cutscene-tests PRIVATE Desperabis::GameCore)
    add_test(NAME timed-meteor-cutscene COMMAND cutscene-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(swamp-tests Scaffold/SwampTests.cpp)
    target_link_libraries(swamp-tests PRIVATE Desperabis::GameCore)
    add_test(NAME swamp-behaviors COMMAND swamp-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(mine-tests Scaffold/MineTests.cpp)
    target_link_libraries(mine-tests PRIVATE Desperabis::GameCore)
    add_test(NAME mine-behaviors COMMAND mine-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(level-nineteen-twenty-tests Scaffold/LevelNineteenTwentyTests.cpp)
    target_link_libraries(level-nineteen-twenty-tests PRIVATE Desperabis::GameCore)
    add_test(NAME level-nineteen-twenty COMMAND level-nineteen-twenty-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(sewer-enemy-tests Scaffold/SewerEnemyTests.cpp)
    target_link_libraries(sewer-enemy-tests PRIVATE Desperabis::GameCore)
    add_test(NAME sewer-enemies COMMAND sewer-enemy-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(cave-level-tests Scaffold/CaveLevelTests.cpp)
    target_link_libraries(cave-level-tests PRIVATE Desperabis::GameCore)
    add_test(NAME cave-levels COMMAND cave-level-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(witch-level-tests Scaffold/WitchLevelTests.cpp)
    target_link_libraries(witch-level-tests PRIVATE Desperabis::GameCore)
    add_test(NAME witch-level COMMAND witch-level-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(savegame-tests Scaffold/SaveGameTests.cpp)
    target_link_libraries(savegame-tests PRIVATE Desperabis::GameCore)
    add_test(NAME native-savegame COMMAND savegame-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SaveGames"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Game/Original")
    add_executable(level-fifteen-trap-tests Scaffold/LevelFifteenTrapTests.cpp)
    target_link_libraries(level-fifteen-trap-tests PRIVATE Desperabis::GameCore)
    add_test(NAME level-fifteen-traps COMMAND level-fifteen-trap-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(dragon-tests Scaffold/DragonTests.cpp)
    target_link_libraries(dragon-tests PRIVATE Desperabis::GameCore)
    add_test(NAME level-fifteen-dragon COMMAND dragon-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(third-part-behavior-tests Scaffold/ThirdPartBehaviorTests.cpp)
    target_link_libraries(third-part-behavior-tests PRIVATE Desperabis::GameCore)
    add_test(NAME third-part-colliders-crabs-oil COMMAND third-part-behavior-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(underwater-tests Scaffold/UnderwaterTests.cpp)
    target_link_libraries(underwater-tests PRIVATE Desperabis::GameCore)
    add_test(NAME player-underwater COMMAND underwater-tests)
    add_executable(weather-tests Scaffold/WeatherTests.cpp)
    target_link_libraries(weather-tests PRIVATE Desperabis::GameCore)
    add_test(NAME level-ten-weather COMMAND weather-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(fog-particle-tests Scaffold/FogParticleTests.cpp)
    target_link_libraries(fog-particle-tests PRIVATE Desperabis::GameCore)
    add_test(NAME swamp-fog COMMAND fog-particle-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(level-progression-tests Scaffold/LevelProgressionTests.cpp)
    target_link_libraries(level-progression-tests PRIVATE Desperabis::GameCore)
    add_test(NAME level-progression COMMAND level-progression-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(enemy-tests Scaffold/EnemyTests.cpp)
    target_link_libraries(enemy-tests PRIVATE Desperabis::GameCore)
    add_test(NAME four-enemy-behaviors COMMAND enemy-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(tutorial-tests Scaffold/TutorialTests.cpp)
    target_link_libraries(tutorial-tests PRIVATE Desperabis::GameCore)
    add_test(NAME tutorial-prompts COMMAND tutorial-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(ambient-tests Scaffold/AmbientTests.cpp)
    target_link_libraries(ambient-tests PRIVATE Desperabis::GameCore)
    add_test(NAME ambient-sound COMMAND ambient-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(game-runtime-tests Scaffold/GameRuntimeTests.cpp)
    target_link_libraries(game-runtime-tests PRIVATE Desperabis::GameCore)
    add_test(NAME game-runtime COMMAND game-runtime-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../NewRenderer/SharedSource/base/GamePlay/GamePlay.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/Scaffold/GameEnums.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SaveGames/Nice/STAND4.SPL")
    add_executable(behavior-recovery-tests Scaffold/Tests.cpp)
    target_link_libraries(behavior-recovery-tests PRIVATE behavior-recovery)
    add_executable(application-flow-tests Scaffold/ApplicationFlowTests.cpp)
    target_link_libraries(application-flow-tests PRIVATE behavior-recovery)
    add_test(NAME application-flow COMMAND application-flow-tests)
    add_executable(application-update-tests Scaffold/ApplicationUpdateTests.cpp)
    target_link_libraries(application-update-tests PRIVATE Desperabis::GameCore)
    add_test(NAME application-update COMMAND application-update-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original")
    add_executable(fireplace-tests Scaffold/FireplaceTests.cpp)
    target_link_libraries(fireplace-tests PRIVATE behavior-recovery)
    add_test(NAME fireplace-behavior COMMAND fireplace-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(particle-tests Scaffold/ParticleTests.cpp)
    target_link_libraries(particle-tests PRIVATE behavior-recovery)
    add_test(NAME particle-spawning COMMAND particle-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL/OBJPOS25.DAT")
    add_executable(floating-debris-tests Scaffold/FloatingDebrisTests.cpp)
    target_link_libraries(floating-debris-tests PRIVATE behavior-recovery)
    add_test(NAME floating-debris COMMAND floating-debris-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(rat-snake-tests Scaffold/RatSnakeTests.cpp)
    target_link_libraries(rat-snake-tests PRIVATE behavior-recovery)
    add_test(NAME rat-snake-behavior COMMAND rat-snake-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(cockroach-tests Scaffold/CockroachTests.cpp)
    target_link_libraries(cockroach-tests PRIVATE behavior-recovery)
    add_test(NAME cockroach-behavior COMMAND cockroach-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Game/Original/DESPERAB.EXE")
    add_executable(bat-indoor-tests Scaffold/BatIndoorTests.cpp)
    target_link_libraries(bat-indoor-tests PRIVATE behavior-recovery)
    add_test(NAME bat-indoor-behavior COMMAND bat-indoor-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(mummy-tests Scaffold/MummyTests.cpp)
    target_link_libraries(mummy-tests PRIVATE behavior-recovery)
    add_test(NAME mummy-behavior COMMAND mummy-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(skeleton-tests Scaffold/SkeletonTests.cpp)
    target_link_libraries(skeleton-tests PRIVATE behavior-recovery)
    add_test(NAME skeleton-behavior COMMAND skeleton-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_executable(damage-tests Scaffold/DamageTests.cpp)
    target_link_libraries(damage-tests PRIVATE behavior-recovery)
    add_test(NAME weapon-damage COMMAND damage-tests)
    add_executable(weapon-tests Scaffold/WeaponTests.cpp)
    target_link_libraries(weapon-tests PRIVATE behavior-recovery)
    add_test(NAME weapon-sequences COMMAND weapon-tests)
    add_executable(ranged-weapon-tests Scaffold/RangedWeaponTests.cpp)
    target_link_libraries(ranged-weapon-tests PRIVATE behavior-recovery)
    add_test(NAME ranged-weapons COMMAND ranged-weapon-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/ANIMS")
    add_executable(player-posture-tests Scaffold/PlayerPostureTests.cpp)
    target_link_libraries(player-posture-tests PRIVATE behavior-recovery)
    add_test(NAME player-posture COMMAND player-posture-tests)
    add_executable(player-look-tests Scaffold/PlayerLookTests.cpp)
    target_link_libraries(player-look-tests PRIVATE behavior-recovery)
    add_test(NAME player-look COMMAND player-look-tests)
    add_executable(player-support-tests Scaffold/PlayerSupportTests.cpp)
    target_link_libraries(player-support-tests PRIVATE behavior-recovery)
    add_test(NAME player-support COMMAND player-support-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Game/Original/DESPERAB.EXE")
    add_executable(player-health-tests Scaffold/PlayerHealthTests.cpp)
    target_link_libraries(player-health-tests PRIVATE behavior-recovery)
    add_test(NAME player-health COMMAND player-health-tests)
    add_executable(level-sixteen-seventeen-tests Scaffold/LevelSixteenSeventeenTests.cpp)
    target_link_libraries(level-sixteen-seventeen-tests PRIVATE Desperabis::GameCore)
    add_test(NAME level-sixteen-seventeen-behaviors COMMAND level-sixteen-seventeen-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/LEVEL")
    add_test(NAME behavior-recovery-routes COMMAND behavior-recovery-tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Game/Original/DESPERAB.EXE"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Data/SourceAssets/Original/SAMP/S_TAB.PRB")
endif()

foreach(target behavior-recovery desperabis-recovery)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()
if(BUILD_TESTING)
    foreach(target cutscene-tests swamp-tests mine-tests level-nineteen-twenty-tests sewer-enemy-tests cave-level-tests savegame-tests tutorial-tests ambient-tests behavior-recovery-tests application-flow-tests application-update-tests fireplace-tests particle-tests floating-debris-tests rat-snake-tests cockroach-tests bat-indoor-tests mummy-tests skeleton-tests damage-tests weapon-tests ranged-weapon-tests game-runtime-tests player-posture-tests player-look-tests player-support-tests player-health-tests level-sixteen-seventeen-tests)
        set_target_properties(${target} PROPERTIES FOLDER "Tests")
        if(MSVC)
            target_compile_options(${target} PRIVATE /W4 /WX)
        else()
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
    endforeach()
endif()
