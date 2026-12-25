cmake_minimum_required(VERSION 3.20)
project(ForgeCore LANGUAGES CXX)

# Núcleo de reglas sin dependencias del motor: se compila y prueba en cualquier
# máquina (también en la nube) y Unreal lo usa por dentro.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# El código vive en Source/ForgeCore para que Unreal lo compile como módulo;
# aquí solo se compilan sus fuentes puras (sin el archivo del módulo de Unreal).
set(FORGE_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Source/ForgeCore)
add_library(ForgeCore
    ${FORGE_CORE_DIR}/Private/DungeonGenerator.cpp
    ${FORGE_CORE_DIR}/Private/DungeonLayout.cpp
    ${FORGE_CORE_DIR}/Private/DungeonRun.cpp
    ${FORGE_CORE_DIR}/Private/Skills.cpp
    ${FORGE_CORE_DIR}/Private/Progression.cpp
    ${FORGE_CORE_DIR}/Private/Experience.cpp
    ${FORGE_CORE_DIR}/Private/Attributes.cpp
    ${FORGE_CORE_DIR}/Private/Simulation.cpp
    ${FORGE_CORE_DIR}/Private/Stamina.cpp
    ${FORGE_CORE_DIR}/Private/Combat.cpp
    ${FORGE_CORE_DIR}/Private/Effects.cpp
    ${FORGE_CORE_DIR}/Private/Feel.cpp
    ${FORGE_CORE_DIR}/Private/Drama.cpp
    ${FORGE_CORE_DIR}/Private/Dodge.cpp
    ${FORGE_CORE_DIR}/Private/Defense.cpp
    ${FORGE_CORE_DIR}/Private/Metrics.cpp
    ${FORGE_CORE_DIR}/Private/Enemy.cpp
    ${FORGE_CORE_DIR}/Private/Boss.cpp
    ${FORGE_CORE_DIR}/Private/BossRig.cpp
    ${FORGE_CORE_DIR}/Private/Death.cpp
    ${FORGE_CORE_DIR}/Private/Weapons.cpp
    ${FORGE_CORE_DIR}/Private/Abilities.cpp
    ${FORGE_CORE_DIR}/Private/Save.cpp
    ${FORGE_CORE_DIR}/Private/Inventory.cpp
    ${FORGE_CORE_DIR}/Private/Door.cpp
    ${FORGE_CORE_DIR}/Private/Camp.cpp
    ${FORGE_CORE_DIR}/Private/Loot.cpp
    ${FORGE_CORE_DIR}/Private/Gathering.cpp
    ${FORGE_CORE_DIR}/Private/Gear.cpp
    ${FORGE_CORE_DIR}/Private/Crafting.cpp
    ${FORGE_CORE_DIR}/Private/SmithQuest.cpp
    ${FORGE_CORE_DIR}/Private/GauntletModel.cpp
    ${FORGE_CORE_DIR}/Private/EnemyOutfit.cpp
    ${FORGE_CORE_DIR}/Private/ArmourModel.cpp
    ${FORGE_CORE_DIR}/Private/CreatureModel.cpp
    ${FORGE_CORE_DIR}/Private/EnemySounds.cpp
    ${FORGE_CORE_DIR}/Private/LowReach.cpp
    ${FORGE_CORE_DIR}/Private/GroundFeet.cpp
    ${FORGE_CORE_DIR}/Private/GuardFit.cpp
    ${FORGE_CORE_DIR}/Private/Presets.cpp
    ${FORGE_CORE_DIR}/Private/Recovery.cpp
    ${FORGE_CORE_DIR}/Private/Trade.cpp
    ${FORGE_CORE_DIR}/Private/Villagers.cpp
    ${FORGE_CORE_DIR}/Private/Village.cpp
    ${FORGE_CORE_DIR}/Private/Graphics.cpp
)
target_include_directories(ForgeCore PUBLIC ${FORGE_CORE_DIR}/Public)
if(MSVC)
    target_compile_options(ForgeCore PRIVATE /W4)
else()
    target_compile_options(ForgeCore PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(forge_dungeon tools/forge_dungeon.cpp)
target_link_libraries(forge_dungeon PRIVATE ForgeCore)

add_executable(forge_sim tools/forge_sim.cpp)
target_link_libraries(forge_sim PRIVATE ForgeCore)

add_executable(forge_boss tools/forge_boss.cpp)
target_link_libraries(forge_boss PRIVATE ForgeCore)

add_executable(forge_fx tools/forge_fx.cpp)
target_link_libraries(forge_fx PRIVATE ForgeCore)

add_executable(forge_gauntlet tools/forge_gauntlet.cpp)
target_link_libraries(forge_gauntlet PRIVATE ForgeCore)

add_executable(forge_creature tools/forge_creature.cpp)
target_link_libraries(forge_creature PRIVATE ForgeCore)

add_executable(forge_outfit tools/forge_outfit.cpp)
target_link_libraries(forge_outfit PRIVATE ForgeCore)

add_executable(forge_armour tools/forge_armour.cpp)
target_link_libraries(forge_armour PRIVATE ForgeCore)

enable_testing()
add_executable(ForgeCoreTests
    tests/TestMain.cpp
    tests/DungeonGeneratorTests.cpp
    tests/DungeonRunTests.cpp
    tests/ProgressionTests.cpp
    tests/ExperienceTests.cpp
    tests/AttributeTests.cpp
    tests/SimulationTests.cpp
    tests/StaminaTests.cpp
    tests/CombatTests.cpp
    tests/FeelTests.cpp
    tests/DramaTests.cpp
    tests/DodgeTests.cpp
    tests/DefenseTests.cpp
    tests/EnemyTests.cpp
    tests/BossTests.cpp
    tests/DeathTests.cpp
    tests/WeaponTests.cpp
    tests/AbilityTests.cpp
    tests/SaveTests.cpp
    tests/InventoryTests.cpp
    tests/RecoveryTests.cpp
    tests/DoorTests.cpp
    tests/RosterTests.cpp
    tests/GatheringTests.cpp
    tests/GearTests.cpp
    tests/CraftingTests.cpp
    tests/TradeTests.cpp
    tests/VillagerTests.cpp
    tests/VillageTests.cpp
    tests/GraphicsTests.cpp
    tests/GauntletModelTests.cpp
    tests/EnemyOutfitTests.cpp
    tests/ArmourModelTests.cpp
    tests/CreatureTests.cpp
    tests/EnemySoundsTests.cpp
    tests/LowReachTests.cpp
    tests/GroundFeetTests.cpp
    tests/GuardFitTests.cpp
)
target_link_libraries(ForgeCoreTests PRIVATE ForgeCore)
add_test(NAME ForgeCoreTests COMMAND ForgeCoreTests)
