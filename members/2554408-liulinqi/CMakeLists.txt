#/****************************************************************************
# Copyright (c) 2013-2014 cocos2d-x.org
# Copyright (c) 2015-2017 Chukong Technologies Inc.
#
# http://www.cocos2d-x.org
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# ****************************************************************************/

cmake_minimum_required(VERSION 3.6)

set(APP_NAME DeckBuilder)

project(${APP_NAME})

if(XCODE)
    if(NOT DEFINED CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET)
        SET (CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET 8.0)
    endif()
endif()

if(NOT DEFINED BUILD_ENGINE_DONE) # to test HelloCpp into root project
    set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
    set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

    include(CocosBuildSet)
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
endif()

# record sources, headers, resources...
set(GAME_SOURCE)
set(GAME_HEADER)

set(GAME_RES_FOLDER
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
    )
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

# add cross-platforms source files and header files 
list(APPEND GAME_SOURCE
     Classes/AppDelegate.cpp
     Classes/MainMenuScene.cpp
     Classes/MainMenuLanding.cpp
     Classes/MenuControls.cpp
     Classes/BattleScene.cpp
     Classes/ContentCatalog.cpp
     Classes/SoloCombat.cpp
     Classes/AdventureRun.cpp
     Classes/Expansion/Upgrade/CardUpgrade.cpp
     Classes/Expansion/Upgrade/AdventureUpgrade.cpp
     Classes/Expansion/Upgrade/UpgradePanel.cpp
     Classes/Expansion/Events/EventCatalog.cpp
     Classes/Expansion/Events/EventManager.cpp
     Classes/Expansion/Events/AdventureEventAccess.cpp
     Classes/Expansion/Events/EventScene.cpp
     Classes/Expansion/Persistence/EventStateCodec.cpp
     Classes/BattleMotion.cpp
     Classes/BattleHud.cpp
     Classes/Persistence/RecordFile.cpp
     Classes/Persistence/AdventureSave.cpp
     Classes/Persistence/AdventureRestore.cpp
     Classes/Statistics/AdventureHistory.cpp
     Classes/Statistics/HistoryOverview.cpp
     Classes/Statistics/AdventureSession.cpp
     Classes/PersonalUi/PersonalProgress.cpp
     Classes/PersonalUi/ProgressPanels.cpp
     Classes/Network/NetProtocol.cpp
     Classes/Network/NetSession.cpp
     Classes/Coop/CoopSession.cpp
     Classes/Coop/CoopCombat.cpp          
     )
list(APPEND GAME_HEADER
     Classes/AppDelegate.h
     Classes/MainMenuScene.h
     Classes/MenuControls.h
     Classes/BattleScene.h
     Classes/BoardUi.h
     Classes/AdventureArt.h
     Classes/BattleMotion.h
     Classes/CardView.h
     Classes/RunState.h
     Classes/ContentCatalog.h
     Classes/SoloCombat.h
     Classes/AdventureRun.h
     Classes/Expansion/Upgrade/CardUpgrade.h
     Classes/Expansion/Upgrade/UpgradePanel.h
     Classes/Expansion/Events/AdventureEvent.h
     Classes/Expansion/Events/EventManager.h
     Classes/Expansion/Events/RunEvents.h
     Classes/Expansion/Events/EventScene.h
     Classes/Expansion/Persistence/EventStateCodec.h
     Classes/Persistence/RecordFile.h
     Classes/Persistence/AdventureSave.h
     Classes/Statistics/AdventureHistory.h
     Classes/Statistics/HistoryOverview.h
     Classes/Statistics/AdventureSession.h
     Classes/PersonalUi/PersonalProgress.h
     Classes/PersonalUi/ProgressPanels.h
     Classes/Network/NetProtocol.h
     Classes/Network/NetSession.h
     Classes/Coop/CoopSession.h
     Classes/Coop/CoopCombat.h 
     )

if(ANDROID)
    # change APP_NAME to the share library name for Android, it's value depend on AndroidManifest.xml
    set(APP_NAME MyGame)
    list(APPEND GAME_SOURCE
         proj.android/app/jni/hellocpp/main.cpp
         )
elseif(LINUX)
    list(APPEND GAME_SOURCE
         proj.linux/main.cpp
         )
elseif(WINDOWS)
    list(APPEND GAME_HEADER
         proj.win32/main.h
         proj.win32/resource.h
         )
    list(APPEND GAME_SOURCE
         proj.win32/main.cpp
         proj.win32/game.rc
         ${common_res_files}
         )
elseif(APPLE)
    if(IOS)
        list(APPEND GAME_HEADER
             proj.ios_mac/ios/AppController.h
             proj.ios_mac/ios/RootViewController.h
             )
        set(APP_UI_RES
            proj.ios_mac/ios/LaunchScreen.storyboard
            proj.ios_mac/ios/LaunchScreenBackground.png
            proj.ios_mac/ios/Images.xcassets
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/ios/main.m
             proj.ios_mac/ios/AppController.mm
             proj.ios_mac/ios/RootViewController.mm
             proj.ios_mac/ios/Prefix.pch
             ${APP_UI_RES}
             )
    elseif(MACOSX)
        set(APP_UI_RES
            proj.ios_mac/mac/Icon.icns
            proj.ios_mac/mac/Info.plist
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/mac/main.cpp
             proj.ios_mac/mac/Prefix.pch
             ${APP_UI_RES}
             )
    endif()
    list(APPEND GAME_SOURCE ${common_res_files})
endif()

# mark app complie info and libs info
set(all_code_files
    ${GAME_HEADER}
    ${GAME_SOURCE}
    )
if(NOT ANDROID)
    add_executable(${APP_NAME} ${all_code_files})
else()
    add_library(${APP_NAME} SHARED ${all_code_files})
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos/platform/android ${ENGINE_BINARY_PATH}/cocos/platform)
    target_link_libraries(${APP_NAME} -Wl,--whole-archive cpp_android_spec -Wl,--no-whole-archive)
endif()

target_link_libraries(${APP_NAME} cocos2d)
if(WIN32)
    target_link_libraries(${APP_NAME} ws2_32)
endif()
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT ${APP_NAME})
set_target_properties(${APP_NAME} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
if(MSVC)
    # Cocos enables /MP for consumers. Cap this Win32 target to fit the local compiler memory budget.
    target_compile_options(${APP_NAME} PRIVATE /utf-8 /MP1)
    target_compile_definitions(${APP_NAME} PRIVATE $<$<CONFIG:Debug>:DECKBUILDER_COMBAT_REPLAY>)
endif()
target_include_directories(${APP_NAME}
        PRIVATE Classes
        PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include/
)

# mark app resources
setup_cocos_app_config(${APP_NAME})
if(APPLE)
    set_target_properties(${APP_NAME} PROPERTIES RESOURCE "${APP_UI_RES}")

    if(MACOSX)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/mac/Info.plist")
    elseif(IOS)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/ios/Info.plist")
        set_xcode_property(${APP_NAME} ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
    endif()

    # For code-signing, set the DEVELOPMENT_TEAM:
    #set_xcode_property(${APP_NAME} DEVELOPMENT_TEAM "GRLXXXX2K9")
elseif(WINDOWS)
    cocos_copy_target_dll(${APP_NAME})
    enable_testing()
    add_subdirectory(Tests/Adventure)
    add_subdirectory(Tests/Coop)
endif()

if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
    cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()
