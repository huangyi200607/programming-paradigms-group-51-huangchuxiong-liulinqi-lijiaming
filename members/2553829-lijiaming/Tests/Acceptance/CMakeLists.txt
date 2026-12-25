cmake_minimum_required(VERSION 3.15)
project(DeckBuilderIndependentTests LANGUAGES CXX)
enable_testing()

set(classes "${CMAKE_CURRENT_LIST_DIR}/../../Classes")
add_library(adventure_rules STATIC
    "${classes}/ContentCatalog.cpp"
    "${classes}/SoloCombat.cpp"
    "${classes}/Expansion/Upgrade/CardUpgrade.cpp"
    "${classes}/Expansion/Events/EventCatalog.cpp"
    "${classes}/Expansion/Events/EventManager.cpp"
    "${classes}/Expansion/Events/AdventureEventAccess.cpp"
    "${classes}/AdventureRun.cpp")
target_include_directories(adventure_rules PUBLIC "${classes}")
target_compile_features(adventure_rules PUBLIC cxx_std_17)

add_library(personal_modules STATIC
    "${classes}/Persistence/RecordFile.cpp"
    "${classes}/Persistence/AdventureSave.cpp"
    "${classes}/Expansion/Persistence/EventStateCodec.cpp"
    "${classes}/Persistence/AdventureRestore.cpp"
    "${classes}/Statistics/AdventureHistory.cpp"
    "${classes}/Statistics/HistoryOverview.cpp"
    "${classes}/Statistics/AdventureSession.cpp")
target_link_libraries(personal_modules PUBLIC adventure_rules)

if(MSVC)
    target_compile_options(adventure_rules PUBLIC /utf-8)
endif()

add_executable(AdventureAcceptance AdventureAcceptance.cpp)
target_link_libraries(AdventureAcceptance PRIVATE adventure_rules)
add_test(NAME AdventureAcceptance COMMAND AdventureAcceptance)

add_executable(PersistenceTest ../Persistence/PersistenceTest.cpp)
target_link_libraries(PersistenceTest PRIVATE personal_modules)
add_test(NAME PersistenceTest COMMAND PersistenceTest)

add_executable(AdventureRestoreTest ../Persistence/AdventureRestoreTest.cpp)
target_link_libraries(AdventureRestoreTest PRIVATE personal_modules)
add_test(NAME AdventureRestoreTest COMMAND AdventureRestoreTest)

add_executable(CheckpointRestartTest ../Persistence/CheckpointRestartTest.cpp)
target_link_libraries(CheckpointRestartTest PRIVATE personal_modules)
add_test(NAME CheckpointRestartTest
    COMMAND "${CMAKE_COMMAND}" "-Dtest_exe=$<TARGET_FILE:CheckpointRestartTest>"
            -P "${CMAKE_CURRENT_LIST_DIR}/../Persistence/RunCheckpointRestart.cmake")

add_executable(StatisticsTest ../Statistics/StatisticsTest.cpp)
target_link_libraries(StatisticsTest PRIVATE personal_modules)
add_test(NAME StatisticsTest COMMAND StatisticsTest)
