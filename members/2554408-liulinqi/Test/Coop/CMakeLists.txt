cmake_minimum_required(VERSION 3.15)
project(CoopTests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()   # ← 独立工程也要这一行，否则 ctest 识别不到测试

set(ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_executable(CoopCombatTest
    CoopCombatTest.cpp
    ${ROOT_DIR}/Classes/Coop/CoopCombat.cpp
    ${ROOT_DIR}/Classes/SoloCombat.cpp
    ${ROOT_DIR}/Classes/ContentCatalog.cpp
    ${ROOT_DIR}/Classes/Expansion/Upgrade/CardUpgrade.cpp
    ${ROOT_DIR}/Classes/Network/NetProtocol.cpp
)
target_include_directories(CoopCombatTest PRIVATE ${ROOT_DIR}/Classes)
if(MSVC)
    target_compile_options(CoopCombatTest PRIVATE /utf-8)
endif()
add_test(NAME CoopCombatTest COMMAND CoopCombatTest)

add_executable(NetProtocolTest
    NetProtocolTest.cpp
    ${ROOT_DIR}/Classes/Network/NetProtocol.cpp
)
target_include_directories(NetProtocolTest PRIVATE ${ROOT_DIR}/Classes)
if(MSVC)
    target_compile_options(NetProtocolTest PRIVATE /utf-8)
endif()
add_test(NAME NetProtocolTest COMMAND NetProtocolTest)