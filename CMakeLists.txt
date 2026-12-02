# SPDX-FileCopyrightText: 2026 LingmoOS Contributors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.16)

project(lingmo-reminders VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
include(CTest)

find_package(LingmoSDK REQUIRED)

add_library(reminders-core STATIC
    src/reminderstore.cpp
)
target_include_directories(reminders-core PUBLIC src)
target_link_libraries(reminders-core PUBLIC Lingmo::SDKBase)

add_library(reminders-ui STATIC
    src/glyphs.cpp
    src/reminderswindow.cpp
)
target_include_directories(reminders-ui PUBLIC src)
target_link_libraries(reminders-ui PUBLIC reminders-core Lingmo::SDK)

add_executable(${PROJECT_NAME} src/main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE REMINDERS_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE reminders-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES lingmo-reminders.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    add_executable(reminders-core-test tests/reminder_store_test.cpp)
    target_link_libraries(reminders-core-test PRIVATE reminders-core GTest::gtest_main)
    add_test(NAME reminders-core COMMAND reminders-core-test)

    add_executable(lingmo-reminders-capture tests/capture.cpp)
    target_link_libraries(lingmo-reminders-capture PRIVATE reminders-ui)
    add_test(NAME reminders-ui-preview COMMAND lingmo-reminders-capture ${CMAKE_CURRENT_BINARY_DIR}/preview)
endif()
