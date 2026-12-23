cmake_minimum_required(VERSION 3.16)
project(Fairweather VERSION 1.2.4 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Test Concurrent)
add_subdirectory(src/radar)

add_library(fairweather_core STATIC
    src/weather_types.h
    src/map_types.h
    src/weather_utils.h
    src/weather_utils.cpp
    src/weather_icons.h
    src/weather_icons.cpp
    src/weather_client.h
    src/weather_client.cpp
    src/tracker_client.h
    src/tracker_client.cpp
    src/weather_map_widget.h
    src/weather_map_widget.cpp
    src/radar_timeline.cpp
    src/settings_manager.h
    src/settings_manager.cpp
    src/weather_logger.h
    src/weather_logger.cpp
    src/theme_manager.h
    src/theme_manager.cpp
    src/update_check.h
    src/update_check.cpp
)

target_include_directories(fairweather_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(fairweather_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Concurrent level2)
find_package(Qt6 QUIET COMPONENTS OpenGLWidgets)
if(TARGET Qt6::OpenGLWidgets)
    target_link_libraries(fairweather_core PRIVATE Qt6::OpenGLWidgets)
    target_compile_definitions(fairweather_core PRIVATE FW_OPENGL)
endif()
target_compile_definitions(fairweather_core PUBLIC _USE_MATH_DEFINES)
if(MSVC)
    target_compile_options(fairweather_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(fairweather_core PRIVATE -Wall -Wextra)
endif()

set(FAIRWEATHER_SOURCES
    src/main.cpp
    src/location_dialog.h
    src/location_dialog.cpp
    src/about_dialog.h
    src/about_dialog.cpp
    src/settings_dialog.h
    src/settings_dialog.cpp
    src/main_window.h
    src/main_window.cpp
)

if(WIN32)
    list(APPEND FAIRWEATHER_SOURCES packaging/windows/fairweather.rc)
elseif(APPLE)
    set(MACOS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/data/fairweather.icns")
    set_source_files_properties(${MACOS_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    list(APPEND FAIRWEATHER_SOURCES ${MACOS_ICON})
endif()

add_executable(fairweather ${FAIRWEATHER_SOURCES})
target_link_libraries(fairweather PRIVATE fairweather_core)
if(MSVC)
    target_compile_options(fairweather PRIVATE /W4 /utf-8)
else()
    target_compile_options(fairweather PRIVATE -Wall -Wextra)
endif()

if(WIN32)
    set_target_properties(fairweather PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(APPLE)
    set_target_properties(fairweather PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME "Fairweather"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.fairweather.Fairweather"
        MACOSX_BUNDLE_BUNDLE_NAME "Fairweather"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "fairweather.icns"
    )
endif()

enable_testing()
add_executable(fairweather_tests tests/test_fairweather.cpp)
target_link_libraries(fairweather_tests PRIVATE fairweather_core Qt6::Test)
if(MSVC)
    target_compile_options(fairweather_tests PRIVATE /W4 /utf-8)
else()
    target_compile_options(fairweather_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME fairweather_tests COMMAND fairweather_tests)
target_compile_definitions(fairweather_tests PRIVATE FAIRWEATHER_PROJECT_VERSION="${PROJECT_VERSION}")

if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)
    install(TARGETS fairweather RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES data/fairweather.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES data/fairweather.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    install(FILES packaging/linux/io.github.fairweather.Fairweather.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
elseif(WIN32)
    install(TARGETS fairweather RUNTIME DESTINATION .)
elseif(APPLE)
    install(TARGETS fairweather BUNDLE DESTINATION .)
endif()
