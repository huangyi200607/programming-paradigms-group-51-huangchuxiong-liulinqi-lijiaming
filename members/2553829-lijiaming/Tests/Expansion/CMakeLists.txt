cmake_minimum_required(VERSION 3.15)
project(DeckBuilderExpansionTests LANGUAGES CXX)
enable_testing()

set(classes "${CMAKE_CURRENT_LIST_DIR}/../../Classes")
add_executable(CardUpgradeTest
    CardUpgradeTest.cpp
    "${classes}/Expansion/Upgrade/CardUpgrade.cpp"
    "${classes}/ContentCatalog.cpp")
target_include_directories(CardUpgradeTest PRIVATE "${classes}")
target_compile_features(CardUpgradeTest PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(CardUpgradeTest PRIVATE /utf-8)
endif()
add_test(NAME CardUpgradeTest COMMAND CardUpgradeTest)

add_library(expansion_adventure STATIC
    "${classes}/AdventureRun.cpp"
    "${classes}/SoloCombat.cpp"
    "${classes}/ContentCatalog.cpp"
    "${classes}/Expansion/Upgrade/CardUpgrade.cpp"
    "${classes}/Expansion/Upgrade/AdventureUpgrade.cpp"
    "${classes}/Expansion/Events/EventCatalog.cpp"
    "${classes}/Expansion/Events/EventManager.cpp"
    "${classes}/Expansion/Events/AdventureEventAccess.cpp"
    "${classes}/Expansion/Persistence/EventStateCodec.cpp"
    "${classes}/Persistence/AdventureSave.cpp"
    "${classes}/Persistence/AdventureRestore.cpp"
    "${classes}/Persistence/RecordFile.cpp"
    "${classes}/Statistics/AdventureSession.cpp"
    "${classes}/Statistics/AdventureHistory.cpp")
target_include_directories(expansion_adventure PUBLIC "${classes}")
target_compile_features(expansion_adventure PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(expansion_adventure PUBLIC /utf-8)
endif()
add_executable(CardUpgradeIntegrationTest CardUpgradeIntegrationTest.cpp)
target_link_libraries(CardUpgradeIntegrationTest PRIVATE expansion_adventure)
add_test(NAME CardUpgradeIntegrationTest COMMAND CardUpgradeIntegrationTest)

add_executable(EventSystemTest
    EventSystemTest.cpp
    "${classes}/ContentCatalog.cpp"
    "${classes}/Expansion/Events/EventCatalog.cpp"
    "${classes}/Expansion/Events/EventManager.cpp"
    "${classes}/Expansion/Persistence/EventStateCodec.cpp"
    "${classes}/Persistence/RecordFile.cpp")
target_include_directories(EventSystemTest PRIVATE "${classes}")
target_compile_features(EventSystemTest PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(EventSystemTest PRIVATE /utf-8)
endif()
add_test(NAME EventSystemTest COMMAND EventSystemTest)

add_executable(EventAdventureIntegrationTest EventAdventureIntegrationTest.cpp)
target_link_libraries(EventAdventureIntegrationTest PRIVATE expansion_adventure)
add_test(NAME EventAdventureIntegrationTest COMMAND EventAdventureIntegrationTest)
