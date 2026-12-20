cmake_minimum_required(VERSION 3.16)
project(Fairweather VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Test)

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
    src/settings_manager.h
    src/settings_manager.cpp
    src/weather_logger.h
    src/weather_logger.cpp
    src/theme_manager.h
    src/theme_manager.cpp
)

target_include_directories(fairweather_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(fairweather_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)
target_compile_options(fairweather_core PRIVATE -Wall -Wextra)

add_executable(fairweather
    src/main.cpp
    src/location_dialog.h
    src/location_dialog.cpp
    src/settings_dialog.h
    src/settings_dialog.cpp
    src/main_window.h
    src/main_window.cpp
)

target_link_libraries(fairweather PRIVATE fairweather_core)
target_compile_options(fairweather PRIVATE -Wall -Wextra)

enable_testing()
add_executable(fairweather_tests tests/test_fairweather.cpp)
target_link_libraries(fairweather_tests PRIVATE fairweather_core Qt6::Test)
target_compile_options(fairweather_tests PRIVATE -Wall -Wextra)
add_test(NAME fairweather_tests COMMAND fairweather_tests)

install(TARGETS fairweather RUNTIME DESTINATION bin)
install(FILES data/fairweather.desktop DESTINATION share/applications)
install(FILES data/fairweather.svg DESTINATION share/icons/hicolor/scalable/apps)
