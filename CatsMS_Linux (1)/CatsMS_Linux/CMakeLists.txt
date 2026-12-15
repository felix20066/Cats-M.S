cmake_minimum_required(VERSION 3.24)
project(CatsMS VERSION 3.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GSTREAMER REQUIRED IMPORTED_TARGET gstreamer-1.0)
pkg_check_modules(GSTREAMER_PBUTILS QUIET IMPORTED_TARGET gstreamer-pbutils-1.0 gstreamer-tag-1.0)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(cats-ms
    src/main.cpp
    src/AppSettings.cpp
    src/AppSettings.h
    src/TrackModel.cpp
    src/TrackModel.h
    src/PlaylistModel.cpp
    src/PlaylistModel.h
    src/PlayerController.cpp
    src/PlayerController.h
)

qt_add_qml_module(cats-ms
    URI CatsMS
    VERSION 1.0
    QML_FILES ui/Main.qml
)

qt_add_resources(cats-ms "cats_assets"
    PREFIX "/cats"
    FILES resources/logo.png
)

target_link_libraries(cats-ms PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2
    PkgConfig::GSTREAMER
)

if (GSTREAMER_PBUTILS_FOUND)
    target_link_libraries(cats-ms PRIVATE PkgConfig::GSTREAMER_PBUTILS)
    target_compile_definitions(cats-ms PRIVATE CATS_HAS_GST_DISCOVERER=1)
    message(STATUS "GStreamer metadata discovery enabled")
else()
    message(WARNING "gstreamer-pbutils was not found: audio metadata will use filenames")
endif()

target_compile_definitions(cats-ms PRIVATE QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)
install(TARGETS cats-ms RUNTIME DESTINATION bin)
