cmake_minimum_required(VERSION 3.24)
project(smoothcursor VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(BUILD_SHARED_LIBS ON)

find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_MODULE_PATH})
set(KDE_INSTALL_USE_QT_SYS_PATHS ON)
set(QT_MAJOR_VERSION 6)
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Widgets Svg DBus)

include(KDEInstallDirs)
include(KDECMakeSettings)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6Config REQUIRED)
find_package(KF6KCMUtils REQUIRED)
find_package(KF6ConfigWidgets REQUIRED)
find_package(KF6WidgetsAddons REQUIRED)
find_package(KWin REQUIRED)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

kcoreaddons_add_plugin(smoothcursor
    SOURCES
        smoothcursor.cpp
        smoothcursor.h
        smoothcursorfactory.h
    INSTALL_NAMESPACE "kwin/effects/plugins"
)

set_target_properties(smoothcursor PROPERTIES PREFIX "")

target_compile_definitions(smoothcursor PRIVATE
    SMOOTH_CURSOR_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/kwin/effects/smoothcursor"
    SMOOTH_CURSOR_SOURCE_CURSOR="${CMAKE_CURRENT_SOURCE_DIR}/cursor.svg"
)

target_link_libraries(smoothcursor PRIVATE
    KWin::kwin
    KF6::CoreAddons
    KF6::ConfigCore
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Svg
)

kcoreaddons_add_plugin(smoothcursor_config
    SOURCES
        kcm/smoothcursorconfig.cpp
    INSTALL_NAMESPACE "kwin/effects/configs"
)

target_link_libraries(smoothcursor_config PRIVATE
    KF6::KCMUtils
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::ConfigWidgets
    KF6::WidgetsAddons
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
)

install(FILES cursor.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/kwin/effects/smoothcursor"
)

install(FILES README.md
    DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/kwin-smoothcursor"
)
