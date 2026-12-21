cmake_minimum_required(VERSION 3.15)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(AdventureRunDemo LANGUAGES CXX)
    enable_testing()
endif()

add_executable(AdventureRunDemo
    AdventureRunDemo.cpp
    ../../Classes/ContentCatalog.cpp
    ../../Classes/SoloCombat.cpp
    ../../Classes/AdventureRun.cpp
)
target_include_directories(AdventureRunDemo PRIVATE ../../Classes)
target_compile_features(AdventureRunDemo PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(AdventureRunDemo PRIVATE /utf-8)
endif()
add_test(NAME AdventureRunDemo COMMAND AdventureRunDemo)
